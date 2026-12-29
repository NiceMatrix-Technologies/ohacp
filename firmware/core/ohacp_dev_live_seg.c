/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Segment transitions on the send side (spec 2.5, 4.4): when the live sender reaches a boundary
 * record it sends SEGMENT_ENDED / SEGMENT_STARTED and the deferred control messages, so they
 * land exactly between the audio of the two segments. Lock held.
 */
#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"

#define EVENTS_ROOM 120u /* SEGMENT_ENDED + SEGMENT_STARTED (2 tracks) with queue headers */

#if OHACP_CFG_CTL_TXQ_BYTES < 160
#error "ohacp_config.h: OHACP_CFG_CTL_TXQ_BYTES must be at least 160: a segment change waits for room for its events and their deferred messages together, and with less it would wait forever"
#endif
typedef char ohacp_dev_txq_min_check[EVENTS_ROOM + OHACP_DEV_POST_MAX <= 160u ? 1 : -1];

/* Transition at the front boundary: events, then deferred messages. Returns 1 if done. */
int ohacp_dev_live_boundary(ohacp_dev_t *d, const ohacp_qrec_t *b)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_dev_transition_t *x = &r->tq[r->tq_head];
    ohacp_segment_ended_t end;
    ohacp_wr_t w;
    uint8_t t, n, want;
    if (r->tq_len == 0u) {
        ohacp_ring_pop(&r->ring, OHACP_QREC_HDR); /* stray boundary: nothing to do */
        return 1;
    }
    want = (uint8_t)((1u << ohacp_dev_layout_tracks(x->start.cfg.layout)) - 1u);
    if (x->has_start && OHACP_CFG_CAPTURE_TIMESTAMPS && (x->start.anchor_valid & want) != want &&
        r->tq_len == 1u && (uint16_t)((uint16_t)ohacp_dev_now(d) - b->t_ms) < OHACP_DEV_STARTED_WAIT_MS) {
        return 0; /* give the first frame a moment to bring its timestamp */
    }
    if (sizeof d->ctlq - d->ctlq_len < EVENTS_ROOM + x->post_len) {
        return 0; /* keep the events in order: wait for room in the control queue */
    }
    if (x->has_end && r->send_valid) {
        end.recording_id = r->id;
        end.segment = r->send.number;
        end.reason = x->end_reason;
        end.track_count = ohacp_dev_layout_tracks(r->send.cfg.layout);
        for (t = 0; t < end.track_count; t++) {
            end.track[t] = t;
            end.end_seq[t] = r->tracks[t].send_seq;
        }
        if (ohacp_dev_ctl_begin(d, &w)) {
            ohacp_evt_write_hdr(&w, OHACP_EV_SEGMENT_ENDED, r->controller);
            ohacp_segment_ended_write(&w, &end);
            ohacp_dev_ctl_commit(d, &w);
        }
        r->send_valid = 0;
    }
    if (x->has_start) {
        r->send = x->start;
        r->send_valid = 1;
        if (ohacp_dev_ctl_begin(d, &w)) {
            ohacp_dev_write_seg_started(d, &r->send, &w);
            ohacp_dev_ctl_commit(d, &w);
        }
        n = ohacp_dev_layout_tracks(r->send.cfg.layout);
        for (t = 0; t < n; t++) {
            r->tracks[t].need_position = 1;
        }
    }
    for (t = 0; t < x->post_len; t = (uint8_t)(t + 1u + x->post[t])) {
        if (ohacp_dev_ctl_begin(d, &w)) {
            ohacp_wr_bytes(&w, x->post + t + 1, x->post[t]);
            ohacp_dev_ctl_commit(d, &w);
        }
    }
    if (r->cap_tq == r->tq_head) {
        r->cap_tq = 0xFFu;
    }
    r->tq_head = (uint8_t)((r->tq_head + 1u) % OHACP_DEV_SEGQ);
    r->tq_len--;
    ohacp_ring_pop(&r->ring, OHACP_QREC_HDR);
    return 1;
}
