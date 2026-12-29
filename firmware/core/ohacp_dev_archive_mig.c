/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * ARCHIVE flash writer (ADR-0010 §2), run from ohacp_dev_poll() in the BLE task. Capture keeps
 * writing to the RAM retention store only; records of ARCHIVE recordings carry HOLD there until
 * this writer has programmed them to flash, at a bounded rate (poll_budget) and never while
 * holding the core lock. Erases (deletions, orphan sectors, superblock
 * switch) only happen while no call audio is on the device.
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_msg_storage.h"
#include "ohacp/ohacp_registry.h"

#if OHACP_DEV_ARCHIVE

#define ARC_BUF (OHACP_CFG_ENC_FRAME_MAX > 64u ? OHACP_CFG_ENC_FRAME_MAX : 64u)

static void storage_state(ohacp_dev_t *d, uint8_t full)
{
    uint8_t body[5];
    ohacp_put_u32(body, ohacp_archive_free_bytes(&d->rec.arc));
    body[4] = full;
    d->rec.arc_full = full;
    ohacp_dev_event(d, OHACP_EV_STORAGE_STATE, 0, body, sizeof body);
}

/* Flash ran out for this recording (spec 5.4): its held records stay in RAM as SPOOL data
 * (delivered or fetched from there); what is not on flash is a STORAGE_FULL gap later. */
static void full(ohacp_dev_t *d, ohacp_dev_srec_t *e)
{
    ohacp_dev_rec_t *r = &d->rec;
    uint8_t slot = (uint8_t)(e - r->srec), t;
    ohacp_srec_t rec;
    uint32_t pos;
    uint16_t n;
    ohacp_dev_lock(d);
    for (t = 0; t < OHACP_DEV_TRACKS; t++) {
        e->full_seq[t] = e->end_seq[t];
    }
    for (pos = r->spool.base; (n = ohacp_spool_read(&r->spool, pos, &rec)) > 0u; pos += n) {
        if (rec.hold && rec.slot == slot) {
            if (rec.track < OHACP_DEV_TRACKS && rec.seq < e->full_seq[rec.track]) {
                e->full_seq[rec.track] = rec.seq;
            }
            ohacp_spool_unhold(&r->spool, &rec, 0);
        }
    }
    ohacp_spool_hold_slot(&r->spool, slot, 0);
    e->arc |= OHACP_DEV_ARC_FULL;
    ohacp_dev_unlock(d);
    if (!r->arc_full) {
        storage_state(d, 1);
    }
}

/* Appends one record; handles a full flash. Returns 1 if written; 0 otherwise (budget set to 0
 * while room is being made, so the caller retries on a later poll). */
static int put(ohacp_dev_t *d, ohacp_dev_srec_t *e, uint8_t type, uint8_t track, uint8_t aux,
               uint32_t seq, const uint8_t *payload, uint32_t len, uint32_t *budget)
{
    ohacp_arec_t a;
    int rc;
    a.type = type;
    a.track = track;
    a.aux = aux;
    a.len = len;
    a.seq = seq;
    rc = ohacp_archive_append(&d->rec.arc, e->arc_id, &a, payload);
    if (rc == OHACP_ARCHIVE_FULL && ohacp_dev_archive_make_room(d, e)) {
        *budget = 0;
        return 0;
    }
    if (rc != 0) {
        full(d, e); /* no room (or several sectors in a row failed: treated the same) */
        return 0;
    }
    *budget = *budget > OHACP_ARCH_REC_HDR + len ? *budget - OHACP_ARCH_REC_HDR - len : 0u;
    return 1;
}

/* META on first use, then changed access sets and segment descriptions. */
static void meta(ohacp_dev_t *d, ohacp_dev_srec_t *e, uint32_t *budget)
{
    uint8_t buf[OHACP_DEV_ARC_SEG_LEN > 32u ? OHACP_DEV_ARC_SEG_LEN : 32u];
    uint8_t i, n, state;
    uint16_t number = 0;
    size_t len = 0;
    if (e->arc_id == 0u) {
        len = ohacp_dev_arc_meta(d, e, buf);
        e->arc_id = ohacp_archive_begin(&d->rec.arc, buf, (uint16_t)len);
        if (e->arc_id == 0u) {
            /* only a full flash frees older recordings, never one that fails to be written */
            if (!ohacp_archive_has_free(&d->rec.arc) && ohacp_dev_archive_make_room(d, e)) {
                *budget = 0; /* try again once a sector is free */
            } else {
                full(d, e);
            }
            return;
        }
        e->arc &= (uint8_t)~OHACP_DEV_ARC_ACCESS;
    }
    if ((e->arc & OHACP_DEV_ARC_ACCESS) != 0u) {
        len = ohacp_dev_arc_access(d, e, buf);
        if (!put(d, e, OHACP_AREC_ACCESS, 0, 0, 0, buf, (uint32_t)len, budget)) {
            return;
        }
        e->arc &= (uint8_t)~OHACP_DEV_ARC_ACCESS;
    }
    if (e->start_due) {
        ohacp_put_u32(buf, e->start_utc_s);
        if (!put(d, e, OHACP_AREC_START, 0, 0, 0, buf, 4, budget)) {
            return;
        }
        e->start_due = 0;
    }
#if OHACP_CFG_CALL_NUMBER
    if ((e->arc & OHACP_DEV_ARC_NUMBER) != 0u) {
        len = ohacp_dev_number_put(&e->number, buf);
        if (!put(d, e, OHACP_AREC_NUMBER, 0, 0, 0, buf, (uint32_t)len, budget)) {
            return;
        }
        e->arc &= (uint8_t)~OHACP_DEV_ARC_NUMBER;
    }
#endif
    if ((e->arc & OHACP_DEV_ARC_STOP) != 0u) {
        return; /* closed: only access changes are still written */
    }
    for (i = 0; i < OHACP_DEV_SSEG_N; i++) {
        ohacp_dev_sseg_t *g;
        ohacp_dev_lock(d); /* capture opens, closes and anchors segments */
        n = e->nsegs;
        g = &e->segs[(e->seg_head + i) % OHACP_DEV_SSEG_N];
        state = i < n ? ohacp_dev_arc_seg_state(g) : 0u;
        if (state != 0u && state != g->arc_written) {
            len = ohacp_dev_arc_seg_put(g, buf);
            number = g->seg.number;
        } else {
            state = 0;
        }
        ohacp_dev_unlock(d);
        if (state != 0u) {
            if (!put(d, e, (state & 2u) ? OHACP_AREC_SEG_END : OHACP_AREC_SEG_START, 0, 0,
                     number, buf, (uint32_t)len, budget)) {
                return;
            }
            ohacp_dev_lock(d);
            if (g->seg.number == number) { /* not reused by a newer segment meanwhile */
                g->arc_written = state;
            }
            ohacp_dev_unlock(d);
        }
    }
}

static ohacp_dev_srec_t *writable(ohacp_dev_t *d, uint8_t slot)
{
    ohacp_dev_srec_t *e = &d->rec.srec[slot];
    uint8_t bad = OHACP_DEV_ARC_FULL | OHACP_DEV_ARC_DEL | OHACP_DEV_ARC_STOP;
    return e->used && (e->arc & OHACP_DEV_ARC_ON) != 0u && (e->arc & bad) == 0u ? e : NULL;
}

/* Moves held records to flash in store order. A recording's records wait for its META. */
static void migrate(ohacp_dev_t *d, uint32_t *budget)
{
    ohacp_dev_rec_t *r = &d->rec;
    uint8_t buf[ARC_BUF];
    ohacp_srec_t rec;
    ohacp_dev_srec_t *e;
    uint32_t pos = r->arc_pos;
    uint16_t n;
    int ok;
    while (*budget > 0u) {
        ohacp_dev_lock(d);
        if ((uint32_t)(pos - r->spool.base) > r->spool.ring.used) {
            pos = r->spool.base;
        }
        while ((n = ohacp_spool_read(&r->spool, pos, &rec)) > 0u && !rec.hold) {
            pos += n;
        }
        e = n > 0u ? writable(d, rec.slot) : NULL;
        if (n > 0u && e == NULL) { /* not written any more (cannot normally happen) */
            ohacp_spool_unhold(&r->spool, &rec, 0);
            ohacp_dev_unlock(d);
            continue;
        }
        if (n == 0u || e->arc_id == 0u ||
            (rec.type == OHACP_SREC_GAP && r->spool.has_last && r->spool.last == pos &&
             rec.slot == r->rslot)) { /* the newest gap may still grow */
            ohacp_dev_unlock(d);
            break;
        }
        if (rec.type == OHACP_SREC_FRAME) {
            ohacp_spool_payload(&r->spool, &rec, buf);
        } else {
            ohacp_put_u16(buf, rec.len);
        }
        ohacp_dev_unlock(d);
        ok = rec.type == OHACP_SREC_FRAME
                 ? put(d, e, OHACP_AREC_FRAME, rec.track, (uint8_t)(rec.aux & OHACP_SREC_VAR),
                       rec.seq, buf, rec.len, budget)
                 : rec.type == OHACP_SREC_GAP
                       ? put(d, e, OHACP_AREC_GAP, rec.track, rec.aux, rec.seq, buf, 2u, budget)
                       : 1;
        if (!ok) {
            continue; /* this recording is full: its records are no longer held */
        }
        ohacp_dev_lock(d);
        if (ohacp_spool_read(&r->spool, pos, &rec) > 0u && rec.hold) {
            ohacp_spool_unhold(&r->spool, &rec, 1);
        }
        ohacp_dev_unlock(d);
        pos += n;
    }
    r->arc_pos = pos;
}

/* Closes stopped recordings once all their data is on flash. */
static void close_stopped(ohacp_dev_t *d, uint32_t *budget)
{
    uint8_t i;
    for (i = 0; i < OHACP_DEV_SREC_N && *budget > 0u; i++) {
        ohacp_dev_srec_t *e = writable(d, i);
        if (e == NULL || e->active || e->arc_id == 0u || d->rec.spool.held[i] != 0u) {
            continue;
        }
        meta(d, e, budget); /* the final segment end */
        if ((e->arc & OHACP_DEV_ARC_FULL) == 0u && *budget > 0u &&
            put(d, e, OHACP_AREC_STOP, 0, 0, 0, NULL, 0, budget)) {
            e->arc |= OHACP_DEV_ARC_STOP;
        }
    }
}

/* Erase work, one sector at most per poll: deletions first, then orphans, then the superblock. A
 * deletion is answered long before its space is free (a call may be on): clients hear of it when
 * nothing is left to erase. */
static void idle_work(ohacp_dev_t *d)
{
    ohacp_dev_rec_t *r = &d->rec;
    uint8_t i;
    for (i = 0; i < OHACP_DEV_SREC_N; i++) {
        ohacp_dev_srec_t *e = &r->srec[i];
        if (e->used && (e->arc & OHACP_DEV_ARC_DEL) != 0u) {
            if (e->arc_id != 0u) {
                (void)ohacp_archive_delete(&r->arc, e->arc_id);
            }
            e->used = 0;
            e->arc = 0;
            r->arc_freed = 1;
            return;
        }
    }
    if (ohacp_dev_idx_poll(d, 1) || ohacp_archive_sweep_orphans(&r->arc) != 0 ||
        ohacp_dev_archive_room(d)) {
        r->arc_freed = 1;
        return;
    }
    (void)ohacp_archive_sb_sync(&r->arc);
    if (r->arc_freed || r->arc_full) {
        uint8_t full = (uint8_t)(r->arc_full && !ohacp_archive_has_free(&r->arc));
        if (r->arc_freed || !full) {
            r->arc_freed = 0;
            storage_state(d, full);
        }
    }
}

#define POLL_UNIT_MS  10u
#define POLL_UNITS_MAX 20u

/* Bytes this poll may write: OHACP_CFG_ARCHIVE_PROG_PER_POLL for every 10 ms since the last one,
 * so the rate does not depend on how often the platform polls; at most 200 ms worth at once. */
static uint32_t poll_budget(ohacp_dev_t *d)
{
    uint32_t now = ohacp_dev_now(d), units = (now - d->rec.arc_poll_ms) / POLL_UNIT_MS;
    d->rec.arc_poll_ms = now;
    units = units < 1u ? 1u : units > POLL_UNITS_MAX ? POLL_UNITS_MAX : units;
    return units * OHACP_CFG_ARCHIVE_PROG_PER_POLL;
}

void ohacp_dev_archive_poll(ohacp_dev_t *d)
{
    uint32_t budget;
    uint8_t i;
    if (!d->rec.arc_ready) {
        return;
    }
    budget = poll_budget(d);
    for (i = 0; i < OHACP_DEV_SREC_N && budget > 0u; i++) {
        ohacp_dev_srec_t *e = &d->rec.srec[i];
        if (e->used && (e->arc & (OHACP_DEV_ARC_ON | OHACP_DEV_ARC_FULL | OHACP_DEV_ARC_DEL)) ==
                           OHACP_DEV_ARC_ON) {
            meta(d, e, &budget);
        }
    }
    migrate(d, &budget);
    close_stopped(d, &budget);
    (void)ohacp_dev_idx_poll(d, 0); /* access changes of recordings only on flash */
    if (!ohacp_dev_measuring(d) &&
        (OHACP_CFG_ARCHIVE_ERASE_IN_CALL || (!ohacp_dev_audio_on(&d->call) && !ohacp_dev_tws_call_elsewhere(d)))) {
        idle_work(d);
    }
}

#else

void ohacp_dev_archive_poll(ohacp_dev_t *d)
{
    (void)d;
}

#endif /* OHACP_DEV_ARCHIVE */
