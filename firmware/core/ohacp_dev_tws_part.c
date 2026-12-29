/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * After an earbud role switch each earbud keeps the part of the recording it captured (ADR-0017).
 * The client is connected to one of them only; that one passes on what the client acknowledged and
 * deleted. This earbud then releases the frames, and deletes its part once every frame of it was
 * acknowledged and the client has deleted the recording.
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

#if OHACP_CFG_TWS && OHACP_DEV_SPOOL

/* Every frame this earbud captured of e is acknowledged. */
static int covered(const ohacp_dev_srec_t *e, const ohacp_ack_commit_t *a)
{
    uint8_t i, t, k, n;
    if (e->nsegs == 0u || e->old_ms != 0u) {
        return 0; /* unknown (some segments are only on flash): the client decides later */
    }
    for (i = 0; i < e->nsegs; i++) {
        const ohacp_dev_sseg_t *g = &e->segs[(e->seg_head + i) % OHACP_DEV_SSEG_N];
        n = ohacp_dev_layout_tracks(g->seg.cfg.layout);
        for (t = 0; t < n; t++) {
            uint32_t from = g->seg.first_seq[t], to = g->end_seq[t];
            int ok = g->ended && from == to;
            for (k = 0; k < a->count && !ok && g->ended; k++) {
                ok = a->track[k] == t && a->next_seq[k] >= to;
            }
            for (k = 0; k < a->nranges && !ok && g->ended; k++) {
                ok = a->ranges[k].track == t && a->ranges[k].from <= from && a->ranges[k].to >= to;
            }
            if (!ok) {
                return 0;
            }
        }
    }
    return 1;
}

/* This earbud's part of a recording that the binding in slot may read, or NULL. */
static ohacp_dev_srec_t *part(ohacp_dev_t *d, uint8_t slot, uint32_t id)
{
    uint8_t i, bit = (uint8_t)(slot < OHACP_CFG_BIND_SLOTS ? 1u << slot : 0u);
    for (i = 0; i < OHACP_DEV_SREC_N; i++) {
        ohacp_dev_srec_t *e = &d->rec.srec[i];
        if (ohacp_dev_store_visible(e) && e->id == id && (e->access & bit) != 0u) {
            return e;
        }
    }
#if OHACP_DEV_ARCHIVE
    for (i = 0; i < OHACP_CFG_ARCHIVE_RECORDINGS; i++) {
        const ohacp_dev_aidx_t *x = &d->rec.aidx[i];
        if (ohacp_dev_idx_visible(x) && x->id == id && (x->access & bit) != 0u) {
            return ohacp_dev_idx_promote(d, i);
        }
    }
#endif
    return NULL;
}

void ohacp_dev_tws_part_acked(ohacp_dev_t *d, uint8_t slot, const uint8_t *body, size_t len)
{
    ohacp_ack_commit_t a;
    ohacp_dev_srec_t *e;
    if (ohacp_ack_commit_read(body, len, &a) != OHACP_OK || (e = part(d, slot, a.recording_id)) == NULL) {
        return;
    }
    e->acked = (uint8_t)covered(e, &a);
    ohacp_dev_store_release(d, (uint8_t)(e - d->rec.srec), &a);
    ohacp_dev_store_gc(d);
}

void ohacp_dev_tws_part_deleted(ohacp_dev_t *d, uint8_t slot, uint32_t id)
{
    ohacp_dev_srec_t *e = part(d, slot, id);
    if (e != NULL && e->acked && !e->active) {
        ohacp_dev_store_delete(d, (uint8_t)(e - d->rec.srec));
    }
}

size_t ohacp_dev_fetch_lost(ohacp_dev_t *d, uint8_t t, uint8_t reason, uint32_t end)
{
    uint32_t next = d->rec.fetch.next[t];
    const ohacp_dev_srec_t *e = &d->rec.srec[d->rec.fetch.slot];
    const ohacp_dev_sseg_t *g;
    uint8_t i;
    ohacp_dev_lock(d); /* capture opens and closes segments */
    if (e->split) {
        g = ohacp_dev_fetch_seg_of(e, t, next);
        if (g != NULL) {
            end = g->ended && g->end_seq[t] < end ? g->end_seq[t] : end;
        } else { /* in no segment of this earbud (spec 5.6) */
            reason = OHACP_GAP_TWS_SWITCH;
            for (i = 0; i < e->nsegs; i++) {
                g = &e->segs[(e->seg_head + i) % OHACP_DEV_SSEG_N];
                if (g->seg.first_seq[t] > next && g->seg.first_seq[t] < end) {
                    end = g->seg.first_seq[t];
                }
            }
        }
    }
    ohacp_dev_unlock(d);
    return ohacp_dev_fetch_gap(d, t, reason, end - next);
}

#endif /* OHACP_CFG_TWS && OHACP_DEV_SPOOL */
