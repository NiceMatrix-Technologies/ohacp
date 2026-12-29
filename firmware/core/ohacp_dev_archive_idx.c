/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Compact index of closed ARCHIVE recordings (ADR-0010): the recording table (ohacp_dev_srec_t,
 * a few hundred bytes each, OHACP_DEV_SREC_N entries) holds recordings being captured, written
 * or read; a recording that is completely on flash moves to a ~32-byte index entry when its
 * table entry is needed, and back (rebuilt from flash) when a client reads it. So many calls can
 * wait on the earphone for the app, not just OHACP_DEV_SREC_N - 1.
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"

#if OHACP_DEV_ARCHIVE

#define AIDX_N OHACP_CFG_ARCHIVE_RECORDINGS

int ohacp_dev_idx_visible(const ohacp_dev_aidx_t *x)
{
    return x->arc_id != 0u && (x->flags & OHACP_DEV_ARC_DEL) == 0u;
}

static int closed(const ohacp_dev_t *d, uint8_t slot)
{
    const ohacp_dev_srec_t *e = &d->rec.srec[slot];
    return ohacp_dev_store_visible(e) && !e->active && e->arc_id != 0u &&
           (e->arc & OHACP_DEV_ARC_STOP) != 0u &&
           (e->arc & (OHACP_DEV_ARC_ACCESS | OHACP_DEV_ARC_NUMBER)) == 0u && !e->start_due &&
           d->rec.spool.held[slot] == 0u && d->rec.rslot != slot &&
           !(d->rec.fetch.active && d->rec.fetch.slot == slot);
}

int ohacp_dev_idx_demote(ohacp_dev_t *d, uint8_t slot)
{
    ohacp_dev_srec_t *e = &d->rec.srec[slot];
    ohacp_dev_aidx_t *x = NULL;
    uint8_t i, t;
    for (i = 0; i < AIDX_N && x == NULL; i++) {
        x = d->rec.aidx[i].arc_id == 0u ? &d->rec.aidx[i] : NULL;
    }
    if (x == NULL) {
        return 0; /* index full: stays in the table */
    }
    x->arc_id = e->arc_id;
    x->id = e->id;
    x->start_utc_s = e->start_utc_s;
    x->duration_ms = ohacp_dev_store_duration_ms(d, e);
    for (t = 0; t < OHACP_DEV_TRACKS; t++) {
        x->end_seq[t] = e->end_seq[t];
    }
    x->segments = e->nsegs_total;
    x->layout = e->layout;
    x->access = e->access;
    x->flags = (uint8_t)((e->arc & OHACP_DEV_ARC_DEL) | (e->start_local ? OHACP_DEV_IDX_LOCAL : 0u));
#if OHACP_CFG_TWS
    x->flags |= (uint8_t)((e->split ? OHACP_DEV_ARC_SPLIT : 0u) | (e->acked ? OHACP_DEV_ARC_ACKED : 0u));
#endif
    ohacp_dev_lock(d);
    ohacp_spool_release_slot(&d->rec.spool, slot); /* RAM copies of what is on flash */
    ohacp_dev_unlock(d);
    e->used = 0;
    e->arc = 0;
    return 1;
}

int ohacp_dev_idx_make_slot(ohacp_dev_t *d)
{
    int best = -1;
    uint8_t i;
    if (d->rec.ring.used > 0u) {
        return -1; /* the send queue may still refer to RAM copies */
    }
    for (i = 0; i < OHACP_DEV_SREC_N; i++) {
        if (closed(d, i) && (best < 0 || d->rec.srec[i].arc_id < d->rec.srec[best].arc_id)) {
            best = i;
        }
    }
    return best >= 0 && ohacp_dev_idx_demote(d, (uint8_t)best) ? best : -1;
}

int ohacp_dev_idx_readable(const ohacp_dev_aidx_t *x, const ohacp_dev_session_t *s)
{
    return ohacp_dev_idx_visible(x) && (s->permissions & OHACP_PERM_STORAGE) != 0u &&
           (((unsigned)x->access >> s->slot) & 1u) != 0u;
}

int ohacp_dev_idx_find(const ohacp_dev_t *d, uint32_t id, const ohacp_dev_session_t *s)
{
    uint8_t i;
    for (i = 0; i < AIDX_N; i++) {
        if (d->rec.aidx[i].id == id && ohacp_dev_idx_readable(&d->rec.aidx[i], s)) {
            return i;
        }
    }
    return -1;
}

ohacp_dev_srec_t *ohacp_dev_idx_promote(ohacp_dev_t *d, int i)
{
    ohacp_dev_aidx_t *x = &d->rec.aidx[i];
    ohacp_dev_srec_t *e;
    int slot = ohacp_dev_store_free_slot(d);
    if (slot < 0) {
        return NULL;
    }
    e = &d->rec.srec[slot];
    if (!ohacp_dev_archive_rebuild(d, e, x->arc_id)) {
        x->flags |= OHACP_DEV_ARC_DEL; /* unreadable now: give its flash back */
        return NULL;
    }
    e->access = x->access; /* newer than flash when a change is still to be written */
    e->arc = (uint8_t)(e->arc | (x->flags & OHACP_DEV_ARC_ACCESS));
    e->start_utc_s = x->start_utc_s;
    e->start_local = (x->flags & OHACP_DEV_IDX_LOCAL) != 0u;
    e->start_due = (x->flags & OHACP_DEV_IDX_START) != 0u;
#if OHACP_CFG_TWS
    e->acked = (x->flags & OHACP_DEV_ARC_ACKED) != 0u;
#endif
    memset(x, 0, sizeof *x);
    return e;
}

void ohacp_dev_idx_entry(const ohacp_dev_t *d, const ohacp_dev_aidx_t *x, ohacp_rec_entry_t *out)
{
    memset(out, 0, sizeof *out);
    out->recording_id = x->id;
    out->state = OHACP_RECSTATE_STOPPED;
    out->retention = OHACP_RETAIN_ARCHIVE;
    out->layout = x->layout;
    out->track_count = ohacp_dev_layout_tracks(x->layout);
    out->segments = x->segments;
    out->start_utc_s = (x->flags & OHACP_DEV_IDX_LOCAL) != 0u ? 0u : x->start_utc_s;
    out->duration_ms = x->duration_ms;
    out->stored_bytes = ohacp_archive_bytes_of(&d->rec.arc, x->arc_id);
}

void ohacp_dev_idx_set_access(ohacp_dev_aidx_t *x, uint8_t access)
{
    if (access != x->access) {
        x->flags |= OHACP_DEV_ARC_ACCESS;
    }
    x->access = access;
    if (access == 0u) {
        x->flags |= OHACP_DEV_ARC_DEL; /* nobody may read it any more (spec 6.9) */
    }
}

/* Writes what changed; 0 when there is no room yet: tried again on later polls. A flash error is not
 * (the change holds until a reboot). */
static int note(ohacp_dev_t *d, ohacp_dev_aidx_t *x, uint8_t type, uint8_t flag, const uint8_t *buf, size_t len)
{
    ohacp_arec_t rec;
    memset(&rec, 0, sizeof rec);
    rec.type = type;
    rec.len = (uint32_t)len;
    if (ohacp_archive_append(&d->rec.arc, x->arc_id, &rec, buf) == OHACP_ARCHIVE_FULL) {
        return 0;
    }
    x->flags &= (uint8_t)~flag;
    return 1;
}

/* Index work from the flash writer: one change or one deletion per call. */
int ohacp_dev_idx_poll(ohacp_dev_t *d, int may_erase)
{
    uint8_t buf[32], i;
    for (i = 0; i < AIDX_N; i++) {
        ohacp_dev_aidx_t *x = &d->rec.aidx[i];
        if (x->arc_id == 0u) {
            continue;
        }
        if ((x->flags & OHACP_DEV_ARC_DEL) != 0u) {
            if (!may_erase) {
                continue;
            }
            (void)ohacp_archive_delete(&d->rec.arc, x->arc_id);
            memset(x, 0, sizeof *x);
            return 1;
        }
        if ((x->flags & OHACP_DEV_ARC_ACCESS) != 0u &&
            note(d, x, OHACP_AREC_ACCESS, OHACP_DEV_ARC_ACCESS, buf, ohacp_dev_arc_access_bits(d, x->access, buf))) {
            return 1;
        }
        if ((x->flags & OHACP_DEV_IDX_START) != 0u) {
            ohacp_put_u32(buf, x->start_utc_s);
            if (note(d, x, OHACP_AREC_START, OHACP_DEV_IDX_START, buf, 4)) {
                return 1;
            }
        }
    }
    return 0;
}

#endif /* OHACP_DEV_ARCHIVE */
