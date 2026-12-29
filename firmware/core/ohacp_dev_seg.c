/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Segments (spec 4.4, 4.9, 5.7, 5.8): segment descriptors, segment switches through boundary
 * records, and attaching / detaching the controller's live stream (configuration choice:
 * ohacp_dev_seg_cfg.c).
 * Callers hold the lock.
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_budget.h"
#include "ohacp/ohacp_registry.h"

void ohacp_dev_seg_desc(const ohacp_dev_t *d, const ohacp_dev_seg_t *s, ohacp_segment_started_t *out)
{
    const ohacp_stream_config_t *c = &s->cfg;
    uint8_t i;
    memset(out, 0, sizeof *out);
    out->recording_id = d->rec.id;
    out->segment = s->number;
    out->reason = s->reason;
    out->layout = c->layout;
    out->track_count = ohacp_dev_layout_tracks(c->layout);
    for (i = 0; i < out->track_count; i++) {
        ohacp_track_desc_t *t = &out->tracks[i];
        t->track = i;
        t->source = ohacp_dev_track_source(c->layout, i);
        t->codec = c->codec;
        t->rate = c->rate;
        t->spf = ohacp_samples_per_frame(c->rate, c->duration);
        t->kbps = c->kbps;
        t->frame_bytes = ohacp_dev_codec_variable(c->codec) ? 0u : ohacp_frame_bytes(c);
        t->flags = OHACP_TRACK_FLAG_ENCRYPTED;
        if (c->codec == OHACP_CODEC_MSBC || c->codec == OHACP_CODEC_CVSD) {
            t->flags |= OHACP_TRACK_FLAG_PASSTHROUGH;
        }
        if (s->anchor_valid & (1u << i)) {
            t->flags |= OHACP_TRACK_FLAG_ANCHOR_VALID;
            t->anchor_us = s->anchor_us[i];
        }
        t->first_seq = s->first_seq[i];
    }
}

void ohacp_dev_write_seg_started(const ohacp_dev_t *d, const ohacp_dev_seg_t *s, ohacp_wr_t *w)
{
    ohacp_segment_started_t desc;
    ohacp_dev_seg_desc(d, s, &desc);
    ohacp_evt_write_hdr(w, OHACP_EV_SEGMENT_STARTED, d->rec.controller);
    ohacp_segment_started_write(w, &desc);
}

/* Sends [len u8][message] ... directly (no queued audio to wait for). */
static void post_now(ohacp_dev_t *d, const uint8_t *post, uint8_t len)
{
    uint8_t i = 0;
    ohacp_wr_t w;
    while (i < len && (uint8_t)(i + 1u + post[i]) <= len) {
        if (ohacp_dev_ctl_begin(d, &w)) {
            ohacp_wr_bytes(&w, post + i + 1, post[i]);
            ohacp_dev_ctl_commit(d, &w);
        }
        i = (uint8_t)(i + 1u + post[i]);
    }
}

/* Puts a boundary record, dropping the oldest audio (CONGESTION) to make room. */
static int put_boundary(ohacp_dev_t *d)
{
    uint8_t t;
    while (!ohacp_dev_q_put(d, OHACP_QREC_BOUNDARY, 0, 0, 0, NULL, 0)) {
        uint32_t dropped = 0;
        for (t = 0; t < OHACP_DEV_TRACKS; t++) {
            dropped += ohacp_dev_q_drop(d, t, 0, OHACP_GAP_CONGESTION);
        }
        if (dropped == 0u) {
            return 0;
        }
    }
    return 1;
}

void ohacp_dev_seg_switch(ohacp_dev_t *d, uint8_t end_reason, uint8_t start_reason, uint8_t pref,
                          const uint8_t *post, uint8_t post_len)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_dev_transition_t *x;
    uint8_t t, n, had = r->capturing;
    int attached = r->controller != 0u;
    if (end_reason != OHACP_DEV_NO_REASON && r->capturing) {
        n = ohacp_dev_layout_tracks(r->cap.cfg.layout);
        for (t = 0; t < n && attached; t++) {
            (void)ohacp_dev_flush_capture_gap(d, t);
        }
        ohacp_dev_store_seg_close(d, end_reason);
        r->capturing = 0;
    }
    if (start_reason != OHACP_DEV_NO_REASON) {
        memset(&r->cap, 0, sizeof r->cap);
        r->cap.number = r->next_segment++;
        r->cap.reason = start_reason;
        r->cap.pref = pref;
        r->cap.cfg = r->prefs[pref];
        n = ohacp_dev_layout_tracks(r->cap.cfg.layout);
        for (t = 0; t < n; t++) {
            ohacp_dev_track_t *k = &r->tracks[t];
            r->cap.first_seq[t] = k->cap_seq;
            k->anchor_ms = ohacp_dev_now(d);
#if OHACP_CFG_PCM_INPUT
            k->k = 0;
            k->frame_valid = 0;
            ohacp_adpcm_init(&k->adpcm);
#endif
        }
        r->capturing = 1;
        ohacp_dev_store_seg_open(d);
        ohacp_dev_notice_seg_start(d); /* call recording notice first (spec 5.11) */
    }
    r->cap_tq = 0xFFu;
    if (!attached) {
        if (start_reason != OHACP_DEV_NO_REASON) {
            r->send = r->cap;
            r->send_valid = 1;
            for (t = 0; t < OHACP_DEV_TRACKS; t++) {
                r->tracks[t].send_seq = r->tracks[t].cap_seq;
                r->tracks[t].ngaps = 0;
            }
        } else if (had) {
            r->send_valid = 0;
        }
        post_now(d, post, post_len);
        return;
    }
    if (r->tq_len == OHACP_DEV_SEGQ || !put_boundary(d)) {
        /* The link has been stalled through several segment changes: resynchronise the client
         * as after a reconnection (re-announced segment, POSITION, LINK gap). */
        uint8_t session = r->controller;
        ohacp_dev_detach(d);
        ohacp_dev_attach(d, session);
        post_now(d, post, post_len);
        return;
    }
    x = &r->tq[(r->tq_head + r->tq_len) % OHACP_DEV_SEGQ];
    memset(x, 0, sizeof *x);
    x->has_end = end_reason != OHACP_DEV_NO_REASON && had;
    x->end_reason = end_reason;
    x->has_start = start_reason != OHACP_DEV_NO_REASON;
    x->start = r->cap;
    if (post_len > 0u && post_len <= sizeof x->post) {
        memcpy(x->post, post, post_len);
        x->post_len = post_len;
    }
    if (x->has_start) {
        r->cap_tq = (uint8_t)((r->tq_head + r->tq_len) % OHACP_DEV_SEGQ);
    }
    r->tq_len++;
}

void ohacp_dev_attach(ohacp_dev_t *d, uint8_t session)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_wr_t w;
    uint8_t t, n;
    r->controller = session;
    if (!r->capturing) {
        r->send_valid = 0;
        return;
    }
    r->send = r->cap;
    r->send_valid = 1;
    n = ohacp_dev_layout_tracks(r->cap.cfg.layout);
    for (t = 0; t < n; t++) {
        ohacp_dev_track_t *k = &r->tracks[t];
        k->ngaps = 0;
        k->ovf_count = 0;
        /* missed while detached: lost (LIVE) or retained for catch-up (SPOOL, spec 5.8) */
        ohacp_dev_headgap_add(d, t, k->send_seq, k->cap_seq - k->send_seq,
                              r->rslot != OHACP_DEV_NO_SLOT ? OHACP_DEV_GAP_SKIP : OHACP_GAP_LINK);
        k->need_position = 1;
        k->msg_sent = 0;
    }
    if (ohacp_dev_ctl_begin(d, &w)) { /* re-announce the running segment (spec 5.8) */
        ohacp_dev_write_seg_started(d, &r->send, &w);
        ohacp_dev_ctl_commit(d, &w);
    }
}

void ohacp_dev_detach(ohacp_dev_t *d)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_qrec_t q;
    uint16_t off = 0, n;
    uint8_t t;
    if (r->controller == 0u) {
        return;
    }
    while ((n = ohacp_dev_q_read(d, off, &q)) > 0u) { /* apply pending transitions silently */
        if (q.type == OHACP_QREC_BOUNDARY && r->tq_len > 0u) {
            ohacp_dev_transition_t *x = &r->tq[r->tq_head];
            post_now(d, x->post, x->post_len);
            if (x->has_start) {
                r->send = x->start;
                r->send_valid = 1;
                for (t = 0; t < OHACP_DEV_TRACKS; t++) {
                    if (r->tracks[t].send_seq < x->start.first_seq[t]) {
                        r->tracks[t].send_seq = x->start.first_seq[t];
                    }
                }
            } else if (x->has_end) {
                r->send_valid = 0;
            }
            r->tq_head = (uint8_t)((r->tq_head + 1u) % OHACP_DEV_SEGQ);
            r->tq_len--;
        }
        off = (uint16_t)(off + n);
    }
    ohacp_ring_clear(&r->ring);
    r->tq_len = 0;
    r->cap_tq = 0xFFu;
    /* a live message that is partly sent is still finished (spec 2.4); ohacp_dev_fetch_reset drops it
     * when the link is gone */
    for (t = 0; t < OHACP_DEV_TRACKS; t++) {
        r->tracks[t].ngaps = 0;
        r->tracks[t].ovf_count = 0;
        /* a frame being captured is still wanted when the recording is retained (SPOOL, spec
         * 5.8); without retention nobody will receive it */
#if OHACP_CFG_PCM_INPUT
        if (r->rslot == OHACP_DEV_NO_SLOT) {
            r->tracks[t].frame_valid = 0;
        }
#endif
    }
    r->controller = 0;
    r->no_ctl_since_ms = ohacp_dev_now(d);
}
