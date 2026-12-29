/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Capture-side writes for retained recordings (spec 5.4, 5.6): segment records, anchors, frames
 * and gaps into the RAM retention store. Called with the lock held (audio task and BLE task
 * share this state).
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"

/* Lock held. */
void ohacp_dev_store_seg_open(ohacp_dev_t *d)
{
    ohacp_dev_srec_t *e = ohacp_dev_store_cur(d);
    ohacp_dev_sseg_t *g;
    if (!OHACP_DEV_SPOOL) {
        return;
    }
    if (e == NULL) {
        return;
    }
    if (e->nsegs_total == 0u && d->rec.cap.reason != OHACP_SEGSTART_TWS_SWITCH) {
        ohacp_dev_clock_stamp(d, e); /* the recording begins with its first audio, not with the wait for it */
    }
    if (e->nsegs == OHACP_DEV_SSEG_N) {
        /* Forget the oldest description; its frames could no longer be parsed by a client
         * that missed it, so they are released too (fetched as NOT_RETAINED). */
        const ohacp_dev_sseg_t *old = &e->segs[e->seg_head];
        uint8_t t;
        for (t = 0; t < OHACP_DEV_TRACKS; t++) {
            if (old->end_seq[t] > old->seg.first_seq[t]) {
                ohacp_spool_release(&d->rec.spool, d->rec.rslot, t, old->seg.first_seq[t],
                                    old->end_seq[t]);
            }
        }
        e->old_ms += ohacp_dev_store_seg_ms(old, old->end_seq[0]);
        e->seg_head = (uint8_t)((e->seg_head + 1u) % OHACP_DEV_SSEG_N);
        e->nsegs--;
    }
    if (e->nsegs_total == 0u) {
        e->layout = d->rec.cap.cfg.layout;
    }
    g = &e->segs[(e->seg_head + e->nsegs) % OHACP_DEV_SSEG_N];
    memset(g, 0, sizeof *g);
    g->seg = d->rec.cap;
#if OHACP_CFG_TWS
    if (g->seg.reason == OHACP_SEGSTART_TWS_SWITCH) {
        e->split = 1;
    }
#endif
    e->nsegs++;
    e->nsegs_total++;
}

static ohacp_dev_sseg_t *last_seg(ohacp_dev_srec_t *e)
{
    return e->nsegs == 0u ? NULL
                          : &e->segs[(e->seg_head + e->nsegs - 1u) % OHACP_DEV_SSEG_N];
}

/* Lock held. */
void ohacp_dev_store_seg_close(ohacp_dev_t *d, uint8_t end_reason)
{
    ohacp_dev_srec_t *e = ohacp_dev_store_cur(d);
    ohacp_dev_sseg_t *g = e != NULL ? last_seg(e) : NULL;
    uint8_t t;
    if (!OHACP_DEV_SPOOL) {
        return;
    }
    if (g == NULL || g->ended) {
        return;
    }
    for (t = 0; t < OHACP_DEV_TRACKS; t++) {
        (void)ohacp_dev_store_flush_gap(d, t);
        g->end_seq[t] = d->rec.tracks[t].cap_seq;
    }
    g->ended = 1;
    g->end_reason = end_reason;
#if OHACP_CFG_TWS
    if (end_reason == OHACP_SEGEND_TWS_SWITCH) {
        e->split = 1;
    }
#endif
}

/* Lock held. */
void ohacp_dev_store_anchor(ohacp_dev_t *d, uint8_t t, uint64_t t_us)
{
    ohacp_dev_srec_t *e = ohacp_dev_store_cur(d);
    ohacp_dev_sseg_t *g = e != NULL ? last_seg(e) : NULL;
    if (!OHACP_DEV_SPOOL) {
        return;
    }
    if (g != NULL && !g->ended) {
        g->seg.anchor_valid |= (uint8_t)(1u << t);
        g->seg.anchor_us[t] = t_us;
    }
}

static void sp_lose(ohacp_dev_track_t *k, uint32_t seq, uint8_t reason)
{
    if (k->sp_gap_count == 0u) {
        k->sp_gap_seq = seq;
        k->sp_gap_reason = reason;
    } else if (k->sp_gap_reason != reason) {
        k->sp_gap_reason = OHACP_GAP_OVERFLOW; /* mixed causes in one pending range */
    }
    k->sp_gap_count++;
}

/* Lock held. */
int ohacp_dev_store_flush_gap(ohacp_dev_t *d, uint8_t t)
{
    ohacp_dev_track_t *k = &d->rec.tracks[t];
    uint32_t n;
    if (d->rec.rslot == OHACP_DEV_NO_SLOT) {
        k->sp_gap_count = 0;
        return 1;
    }
    while (k->sp_gap_count > 0u) {
        n = ohacp_spool_put_gap(&d->rec.spool, d->rec.rslot, t, k->sp_gap_seq, k->sp_gap_count,
                                k->sp_gap_reason);
        if (n == 0u) {
            return 0;
        }
        k->sp_gap_seq += n;
        k->sp_gap_count -= n;
    }
    return 1;
}

/* Lock held. Retains one captured frame (frame == NULL: lost with lost_reason). Returns 1 with
 * its spool position in *pos if it was stored. */
int ohacp_dev_store_frame(ohacp_dev_t *d, uint8_t t, uint32_t seq, const uint8_t *frame,
                          uint16_t len, uint8_t lost_reason, uint32_t *pos)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_dev_srec_t *e = ohacp_dev_store_cur(d);
    ohacp_dev_track_t *k = &r->tracks[t];
    uint8_t aux;
    if (e == NULL) {
        return 0;
    }
    e->end_seq[t] = seq + 1u;
    if (frame == NULL) {
        if (k->sp_gap_count > 0u && k->sp_gap_reason != lost_reason) {
            (void)ohacp_dev_store_flush_gap(d, t);
        }
        sp_lose(k, seq, lost_reason);
        return 0;
    }
    aux = (r->cap.cfg.codec == OHACP_CODEC_OPUS || r->cap.cfg.codec == OHACP_CODEC_SPEEX)
              ? OHACP_SREC_VAR
              : 0u;
    if ((k->sp_gap_count > 0u && !ohacp_dev_store_flush_gap(d, t)) ||
        !ohacp_spool_put_frame(&r->spool, r->rslot, t, seq, aux, frame, len, pos)) {
        /* full of undelivered, unacknowledged audio (ARCHIVE: flash full, RAM holds the rest) */
#if OHACP_DEV_ARCHIVE
        sp_lose(k, seq, (e->arc & OHACP_DEV_ARC_FULL) != 0u ? OHACP_GAP_STORAGE_FULL
                                                            : OHACP_GAP_OVERFLOW);
#else
        sp_lose(k, seq, OHACP_GAP_OVERFLOW);
#endif
        r->sp_overflow = 1;
        return 0;
    }
    return 1;
}
