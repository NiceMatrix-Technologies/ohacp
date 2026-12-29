/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Room for new recordings (ARCHIVE, spec 5.4, ADR-0010 §6): flash and the recording table are
 * finite, and recordings that never reach the app must not block the next calls. While no app
 * is connected and an erase is allowed (no call audio), the oldest stopped ARCHIVE recording is
 * deleted when free flash falls below OHACP_CFG_ARCHIVE_RESERVE_PCT of the area, or when the
 * capture policy is on and the table has no free entry for the next call. Whole recordings
 * only, oldest first, never one that is still recording. Each deletion is counted (persisted,
 * GET_STATUS STORAGE_LOST) so the app can tell the user. The most recent stopped recording is
 * never deleted for the reserve. A call cannot erase, so the reserve is what the next call can
 * record; when the flash is full while an erase is allowed (after the call, or on chips verified
 * for erasing during calls), the oldest recording other than the one being written is deleted
 * at once instead; otherwise the rest is a STORAGE_FULL gap.
 */
#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"

#if OHACP_DEV_ARCHIVE

static int app_connected(const ohacp_dev_t *d)
{
    uint8_t i;
    for (i = 0; i < OHACP_CFG_MAX_SESSIONS; i++) {
        if (d->sessions[i].active) {
            return 1;
        }
    }
    return 0;
}

static int need_room(ohacp_dev_t *d)
{
    const ohacp_archive_t *a = &d->rec.arc;
    if ((uint64_t)ohacp_archive_free_bytes(a) * 100u <
        (uint64_t)ohacp_archive_capacity(a) * OHACP_CFG_ARCHIVE_RESERVE_PCT) {
        return 1;
    }
#if OHACP_DEV_AUTO
    if (d->rec.policy_on && ohacp_dev_store_free_slot(d) < 0) {
        return 1; /* the next call needs a table entry */
    }
#endif
    return 0;
}

/* Oldest stopped recording that is completely on flash, other than keep and the one being
 * fetched; with keep_newest the most recent such recording is never chosen. Returns a table
 * slot, OHACP_DEV_SREC_N + index entry, or -1. */
static int oldest(const ohacp_dev_t *d, const ohacp_dev_srec_t *keep, int keep_newest)
{
    int best = -1, n = 0;
    uint32_t best_id = 0;
    uint8_t i;
    for (i = 0; i < OHACP_DEV_SREC_N; i++) {
        const ohacp_dev_srec_t *e = &d->rec.srec[i];
        if (e == keep || !ohacp_dev_store_visible(e) || e->active || e->arc_id == 0u ||
            (e->arc & (OHACP_DEV_ARC_STOP | OHACP_DEV_ARC_FULL)) == 0u ||
            d->rec.spool.held[i] != 0u || (d->rec.fetch.active && d->rec.fetch.slot == i)) {
            continue;
        }
        n++;
        if (best < 0 || e->arc_id < best_id) {
            best = i;
            best_id = e->arc_id;
        }
    }
    for (i = 0; i < OHACP_CFG_ARCHIVE_RECORDINGS; i++) {
        const ohacp_dev_aidx_t *x = &d->rec.aidx[i];
        if (!ohacp_dev_idx_visible(x)) {
            continue;
        }
        n++;
        if (best < 0 || x->arc_id < best_id) {
            best = OHACP_DEV_SREC_N + i;
            best_id = x->arc_id;
        }
    }
    return keep_newest && n < 2 ? -1 : best;
}

static void drop(ohacp_dev_t *d, int which)
{
    ohacp_archive_note_lost(&d->rec.arc);
    if (which >= (int)OHACP_DEV_SREC_N) {
        d->rec.aidx[which - (int)OHACP_DEV_SREC_N].flags |= OHACP_DEV_ARC_DEL;
    } else {
        ohacp_dev_store_delete(d, (uint8_t)which); /* erased on the next polls (idle work) */
    }
}

int ohacp_dev_archive_room(ohacp_dev_t *d)
{
    int slot;
    if (app_connected(d) || !need_room(d) || (slot = oldest(d, NULL, 1)) < 0) {
        return 0;
    }
    drop(d, slot);
    return 1;
}

int ohacp_dev_archive_make_room(ohacp_dev_t *d, const ohacp_dev_srec_t *keep)
{
    uint8_t i;
    int slot;
    if (ohacp_dev_measuring(d)) {
        return 0; /* a measurement never pushes out a recording */
    }
    if (!OHACP_CFG_ARCHIVE_ERASE_IN_CALL && (ohacp_dev_audio_on(&d->call) || ohacp_dev_tws_call_elsewhere(d))) {
        return 0; /* no erase during a call: what does not fit is a STORAGE_FULL gap */
    }
    for (i = 0; i < OHACP_DEV_SREC_N; i++) {
        if (d->rec.srec[i].used && (d->rec.srec[i].arc & OHACP_DEV_ARC_DEL) != 0u) {
            return 1; /* a deletion is being erased: wait for it */
        }
    }
    for (i = 0; i < OHACP_CFG_ARCHIVE_RECORDINGS; i++) {
        if (d->rec.aidx[i].arc_id != 0u && (d->rec.aidx[i].flags & OHACP_DEV_ARC_DEL) != 0u) {
            return 1;
        }
    }
    if (ohacp_archive_has_orphans(&d->rec.arc)) {
        return 1;
    }
    if ((slot = oldest(d, keep, 0)) < 0) {
        return 0;
    }
    drop(d, slot);
    return 1;
}

uint32_t ohacp_dev_archive_lost(const ohacp_dev_t *d)
{
    return d->rec.arc_ready ? d->rec.arc.lost : 0u;
}

#endif /* OHACP_DEV_ARCHIVE */
