/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Retained recordings (spec 5.4-5.6, 6.9): the recording table, access sets, deletion. The
 * capture-side writes are in ohacp_dev_store_cap.c.
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"

#if OHACP_CFG_BIND_SLOTS > 8
#error "ohacp_config.h: access sets hold at most 8 binding slots"
#endif

void ohacp_dev_store_init(ohacp_dev_t *d)
{
    uint16_t cap = OHACP_DEV_SPOOL ? (uint16_t)OHACP_CFG_SPOOL_BYTES : 0u;
    if (d->cfg.spool_bytes != 0u && d->cfg.spool_bytes < cap) {
        cap = d->cfg.spool_bytes;
    }
    d->rec.rslot = OHACP_DEV_NO_SLOT;
    ohacp_spool_init(&d->rec.spool, d->rec.spool_buf, cap);
}

int ohacp_dev_store_free_slot(ohacp_dev_t *d)
{
    uint8_t i;
    for (i = 0; OHACP_DEV_SPOOL && i < OHACP_DEV_SREC_N; i++) {
        if (!d->rec.srec[i].used) {
            return i;
        }
    }
#if OHACP_DEV_ARCHIVE
    return ohacp_dev_idx_make_slot(d); /* a closed recording moves to the compact index */
#else
    return -1;
#endif
}

int ohacp_dev_store_create(ohacp_dev_t *d)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_dev_srec_t *e;
    uint8_t i;
    int slot = ohacp_dev_store_free_slot(d);
    if (slot < 0) {
        return -1;
    }
    e = &r->srec[slot];
    memset(e, 0, sizeof *e);
    e->used = 1;
    e->active = 1;
    e->id = r->id;
    e->retention = r->retention;
    e->layout = r->prefs[0].layout;
    for (i = 0; i < OHACP_CFG_BIND_SLOTS; i++) { /* access set at creation (spec 6.9) */
        if (d->bindings[i].used && (d->bindings[i].permissions & OHACP_PERM_STORAGE) != 0u) {
            e->access |= (uint8_t)(1u << i);
        }
    }
    ohacp_dev_clock_stamp(d, e);
#if OHACP_DEV_ARCHIVE
    if (e->retention == OHACP_RETAIN_ARCHIVE) {
        e->arc = OHACP_DEV_ARC_ON; /* META written by the flash writer (ohacp_dev_archive_mig.c) */
        ohacp_spool_hold_slot(&r->spool, (uint8_t)slot, 1);
    }
#endif
    r->rslot = (uint8_t)slot;
    ohacp_dev_number_stored(d);
    return slot;
}

int ohacp_dev_store_visible(const ohacp_dev_srec_t *e)
{
#if OHACP_DEV_ARCHIVE
    return e->used && (e->arc & OHACP_DEV_ARC_DEL) == 0u;
#else
    return e->used;
#endif
}

void ohacp_dev_store_set_access(ohacp_dev_srec_t *e, uint8_t access)
{
#if OHACP_DEV_ARCHIVE
    if (access != e->access && (e->arc & OHACP_DEV_ARC_ON) != 0u) {
        e->arc |= OHACP_DEV_ARC_ACCESS;
    }
#endif
    e->access = access;
}

ohacp_dev_srec_t *ohacp_dev_store_cur(ohacp_dev_t *d)
{
    return d->rec.rslot == OHACP_DEV_NO_SLOT ? NULL : &d->rec.srec[d->rec.rslot];
}

uint32_t ohacp_dev_store_seg_ms(const ohacp_dev_sseg_t *g, uint32_t open_end)
{
    uint32_t end = g->ended ? g->end_seq[0] : open_end;
    return (uint32_t)((uint64_t)(end - g->seg.first_seq[0]) *
                      ohacp_duration_us(g->seg.cfg.duration) / 1000u);
}

/* The recording stopped: its data stays until acknowledged or deleted. */
void ohacp_dev_store_finish(ohacp_dev_t *d)
{
    ohacp_dev_srec_t *e;
    uint8_t t;
    if (!OHACP_DEV_SPOOL) {
        return;
    }
    ohacp_dev_lock(d);
    e = ohacp_dev_store_cur(d);
    if (e != NULL) {
        for (t = 0; t < OHACP_DEV_TRACKS; t++) {
            (void)ohacp_dev_store_flush_gap(d, t);
        }
        e->active = 0;
        d->rec.rslot = OHACP_DEV_NO_SLOT;
    }
    ohacp_dev_unlock(d);
    if (e != NULL && e->access == 0u) { /* nobody may read it (no STORAGE binding) */
        ohacp_dev_store_delete(d, (uint8_t)(e - d->rec.srec));
    }
    ohacp_dev_store_gc(d);
}

/* Frees table entries of stopped recordings that hold no data any more. */
void ohacp_dev_store_gc(ohacp_dev_t *d)
{
    uint8_t i;
    for (i = 0; OHACP_DEV_SPOOL && i < OHACP_DEV_SREC_N; i++) {
        ohacp_dev_srec_t *e = &d->rec.srec[i];
        if (e->used && !e->active && d->rec.spool.bytes[i] == 0u &&
#if OHACP_DEV_ARCHIVE
            (e->arc & OHACP_DEV_ARC_ON) == 0u && /* kept until DELETE_RECORDING (spec 5.4) */
#endif
            !(d->rec.fetch.active && d->rec.fetch.slot == i)) {
            e->used = 0;
        }
    }
}

int ohacp_dev_store_access(const ohacp_dev_t *d, const ohacp_dev_srec_t *e,
                           const ohacp_dev_session_t *s)
{
    (void)d;
    return (s->permissions & OHACP_PERM_STORAGE) != 0u && ((e->access >> s->slot) & 1u) != 0u;
}

ohacp_dev_srec_t *ohacp_dev_store_find(ohacp_dev_t *d, uint32_t id, const ohacp_dev_session_t *s)
{
    uint8_t i;
    for (i = 0; OHACP_DEV_SPOOL && i < OHACP_DEV_SREC_N; i++) {
        ohacp_dev_srec_t *e = &d->rec.srec[i];
        if (ohacp_dev_store_visible(e) && e->id == id && ohacp_dev_store_access(d, e, s)) {
            return e;
        }
    }
#if OHACP_DEV_ARCHIVE
    {
        int x = ohacp_dev_idx_find(d, id, s);
        if (x >= 0) {
            return ohacp_dev_idx_promote(d, x); /* read back from flash (NULL: table busy) */
        }
    }
#endif
    return NULL;
}

uint8_t ohacp_dev_store_missing(const ohacp_dev_t *d, uint32_t id, const ohacp_dev_session_t *s)
{
#if OHACP_CFG_TWS
    if (d->rec.id == id && d->rec.state != OHACP_RECSTATE_STOPPED && d->rec.rslot == OHACP_DEV_NO_SLOT &&
        d->rec.retention != OHACP_RETAIN_LIVE) {
        return OHACP_ST_BUSY; /* taken over from the other earbud, the call audio is not here yet */
    }
#endif
#if OHACP_DEV_ARCHIVE
    if (ohacp_dev_idx_find(d, id, s) >= 0) {
        return OHACP_ST_BUSY;
    }
#else
    (void)d, (void)id, (void)s;
#endif
    return OHACP_ST_NOT_FOUND;
}

uint32_t ohacp_dev_store_duration_ms(const ohacp_dev_t *d, const ohacp_dev_srec_t *e)
{
    uint32_t ms = e->old_ms;
    uint8_t i;
    for (i = 0; i < e->nsegs; i++) {
        ms += ohacp_dev_store_seg_ms(&e->segs[(e->seg_head + i) % OHACP_DEV_SSEG_N],
                     d->rec.tracks[0].cap_seq);
    }
    return ms;
}

void ohacp_dev_store_release(ohacp_dev_t *d, uint8_t slot, const ohacp_ack_commit_t *a)
{
    uint8_t i;
    ohacp_dev_lock(d);
    for (i = 0; i < a->count; i++) {
        if (a->track[i] < OHACP_DEV_TRACKS && a->next_seq[i] > 0u) {
            ohacp_spool_release(&d->rec.spool, slot, a->track[i], 0, a->next_seq[i]);
        }
    }
    for (i = 0; i < a->nranges; i++) {
        if (a->ranges[i].track < OHACP_DEV_TRACKS) {
            ohacp_spool_release(&d->rec.spool, slot, a->ranges[i].track, a->ranges[i].from,
                                a->ranges[i].to);
        }
    }
    ohacp_dev_unlock(d);
}

void ohacp_dev_store_delete(ohacp_dev_t *d, uint8_t slot)
{
    ohacp_dev_lock(d);
    ohacp_spool_release_slot(&d->rec.spool, slot);
    ohacp_dev_unlock(d);
    ohacp_dev_fetch_abort(d, slot, OHACP_ST_NOT_FOUND);
#if OHACP_DEV_ARCHIVE
    ohacp_spool_hold_slot(&d->rec.spool, slot, 0);
    if (d->rec.srec[slot].arc_id != 0u) {
        d->rec.srec[slot].arc |= OHACP_DEV_ARC_DEL; /* erased when no call audio is on */
        (void)ohacp_dev_idx_demote(d, slot);        /* frees the table entry meanwhile */
        return;
    }
    d->rec.srec[slot].arc = 0;
#endif
    d->rec.srec[slot].used = 0;
}

/* A binding was removed (spec 6.9): drop it from every access set; recordings nobody can read
 * any more are deleted at once (the one being captured is stopped first). */
void ohacp_dev_store_binding_removed(ohacp_dev_t *d, uint8_t bslot, uint8_t state_reason)
{
    uint8_t i;
    for (i = 0; OHACP_DEV_SPOOL && i < OHACP_DEV_SREC_N; i++) {
        ohacp_dev_srec_t *e = &d->rec.srec[i];
        if (!ohacp_dev_store_visible(e)) {
            continue;
        }
        ohacp_dev_store_set_access(e, (uint8_t)(e->access & ~(1u << bslot)));
        if (e->access == 0u) {
            if (e->active && d->rec.state != OHACP_RECSTATE_STOPPED) {
                ohacp_dev_rec_finish(d, OHACP_SEGEND_RECORDING_STOP, state_reason, NULL);
            }
            ohacp_dev_store_delete(d, i);
        }
    }
#if OHACP_DEV_ARCHIVE
    for (i = 0; i < OHACP_CFG_ARCHIVE_RECORDINGS; i++) {
        ohacp_dev_aidx_t *x = &d->rec.aidx[i];
        if (ohacp_dev_idx_visible(x)) {
            ohacp_dev_idx_set_access(x, (uint8_t)(x->access & ~(1u << bslot)));
        }
    }
#endif
}
