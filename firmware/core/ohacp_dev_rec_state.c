/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Recording state (spec 5.4, 5.8, 5.10): state events, call changes, downgrade, timeouts. */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

#define POST_ROOM OHACP_DEV_POST_MAX

typedef struct {
    uint8_t buf[POST_ROOM];
    uint8_t len;
} post_t;

static void post_add(post_t *p, const ohacp_wr_t *w)
{
    if (!w->err && p->len + 1u + w->pos <= POST_ROOM) {
        p->buf[p->len] = (uint8_t)w->pos;
        memcpy(p->buf + p->len + 1u, w->p, w->pos);
        p->len = (uint8_t)(p->len + 1u + w->pos);
    }
}

static void post_state(ohacp_dev_t *d, post_t *p, uint8_t reason)
{
    uint8_t m[12];
    ohacp_wr_t w;
    ohacp_recording_state_t st;
    int session = ohacp_dev_rec_audience(d);
    if (session < 0) {
        return;
    }
    st.recording_id = d->rec.id;
    st.state = d->rec.state;
    st.retention = d->rec.retention;
    st.reason = reason;
    ohacp_wr_init(&w, m, sizeof m);
    ohacp_evt_write_hdr(&w, OHACP_EV_RECORDING_STATE, (uint8_t)session);
    ohacp_recording_state_write(&w, &st);
    post_add(p, &w);
}

static void post_rsp(post_t *p, const ohacp_req_t *q, uint8_t status)
{
    uint8_t m[8];
    ohacp_wr_t w;
    ohacp_wr_init(&w, m, sizeof m);
    ohacp_rsp_write_hdr(&w, q->opcode, q->session, q->seq, status);
    post_add(p, &w);
}

void ohacp_dev_rec_state_event(ohacp_dev_t *d, uint8_t reason)
{
    post_t p = {{0}, 0};
    ohacp_wr_t w;
    post_state(d, &p, reason);
    if (p.len > 0u && ohacp_dev_ctl_begin(d, &w)) {
        ohacp_wr_bytes(&w, p.buf + 1, p.buf[0]);
        ohacp_dev_ctl_commit(d, &w);
    }
}

void ohacp_dev_control_event(ohacp_dev_t *d)
{
    uint8_t c = d->rec.controller;
    ohacp_dev_event(d, OHACP_EV_CONTROL_CHANGED, 0, &c, 1);
}

void ohacp_dev_rec_init(ohacp_dev_t *d)
{
    memset(&d->rec, 0, sizeof d->rec);
    d->rec.state = OHACP_RECSTATE_STOPPED;
    d->rec.cap_tq = 0xFFu;
    ohacp_ring_init(&d->rec.ring, d->rec.ring_buf, OHACP_CFG_AUDIO_RING_BYTES);
    ohacp_dev_store_init(d);
}

int ohacp_dev_audio_on(const ohacp_call_state_t *c)
{
    return c->state == OHACP_CALL_ACTIVE && c->route == OHACP_ROUTE_DEVICE;
}

/* Ends the recording; post carries the RECORDING_STATE (and response) after SEGMENT_ENDED. */
void ohacp_dev_rec_finish(ohacp_dev_t *d, uint8_t end_reason, uint8_t state_reason,
                          const ohacp_req_t *q)
{
    post_t p = {{0}, 0};
    d->rec.state = OHACP_RECSTATE_STOPPED;
    ohacp_dev_auto_ended(d, state_reason);
    post_state(d, &p, state_reason);
    if (q != NULL) {
        post_rsp(&p, q, OHACP_ST_OK);
    }
    ohacp_dev_lock(d);
    if (d->rec.capturing) {
        ohacp_dev_seg_switch(d, end_reason, OHACP_DEV_NO_REASON, 0, p.buf, p.len);
        ohacp_dev_unlock(d);
        ohacp_dev_store_finish(d);
        return;
    }
    ohacp_dev_unlock(d);
    ohacp_dev_store_finish(d);
    {
        uint8_t i = 0;
        ohacp_wr_t w;
        while (i < p.len) {
            if (ohacp_dev_ctl_begin(d, &w)) {
                ohacp_wr_bytes(&w, p.buf + i + 1, p.buf[i]);
                ohacp_dev_ctl_commit(d, &w);
            }
            i = (uint8_t)(i + 1u + p.buf[i]);
        }
    }
}

void ohacp_dev_downgrade(ohacp_dev_t *d)
{
    ohacp_dev_rec_t *r = &d->rec;
    int idx;
    uint8_t t;
    if (!r->capturing || r->tq_len > 0u ||
        (idx = ohacp_dev_pick_pref(d, (uint8_t)(r->cap.pref + 1u), 1)) < 0) {
        return;
    }
    for (t = 0; t < OHACP_DEV_TRACKS; t++) { /* queued audio is reported as CONGESTION first */
        (void)ohacp_dev_q_drop(d, t, 1, OHACP_GAP_CONGESTION);
    }
    ohacp_dev_seg_switch(d, OHACP_SEGEND_CONFIG_CHANGE, OHACP_SEGSTART_DOWNGRADE, (uint8_t)idx,
                         NULL, 0);
    r->floor = (uint8_t)idx;
    r->downgraded = 1;
    r->downgrade_ms = ohacp_dev_now(d);
}

void ohacp_dev_rec_session_gone(ohacp_dev_t *d, uint8_t session, int notify)
{
    if (session == 0u || d->rec.controller != session) {
        return;
    }
    ohacp_dev_lock(d);
    ohacp_dev_detach(d);
    ohacp_dev_unlock(d);
    if (notify) {
        ohacp_dev_control_event(d);
    }
}

void ohacp_dev_rec_call_changed(ohacp_dev_t *d, const ohacp_call_state_t *old)
{
    ohacp_dev_rec_t *r = &d->rec;
    uint8_t on = (uint8_t)ohacp_dev_audio_on(&d->call), was = r->audio_on, reason;
    int idx;
    post_t p = {{0}, 0};
    r->audio_on = on;
    ohacp_dev_auto_call_state(d, old->state);
    if (ohacp_dev_tws_call(d, on)) {
        return; /* the other earbud records, or its recording goes on here */
    }
    if (r->state == OHACP_RECSTATE_STOPPED) {
        if (!was && on) {
            ohacp_dev_auto_call(d); /* capture policy (spec 5.9) */
        }
        return;
    }
    if (was && (!on || old->sco_codec != d->call.sco_codec)) {
        int ended = d->call.state == OHACP_CALL_IDLE;
        uint8_t end = !on ? (ended ? OHACP_SEGEND_CALL_END : OHACP_SEGEND_ROUTE_AWAY)
                          : OHACP_SEGEND_SCO_CODEC_CHANGE;
        if (ended && (r->flags & 1u)) { /* STOP_AT_CALL_END */
            ohacp_dev_rec_finish(d, end, OHACP_RECREASON_CALL_END, NULL);
            return;
        }
        idx = on ? ohacp_dev_pick_pref(d, r->floor, 1) : -1;
        if (idx < 0) {
            r->state = OHACP_RECSTATE_ARMED;
            post_state(d, &p, on ? OHACP_RECREASON_ERROR : OHACP_RECREASON_CALL_END);
        }
        ohacp_dev_lock(d);
        ohacp_dev_seg_switch(d, end, idx < 0 ? OHACP_DEV_NO_REASON : OHACP_SEGSTART_SCO_CODEC_CHANGE,
                             (uint8_t)(idx < 0 ? 0 : idx), p.buf, p.len);
        ohacp_dev_unlock(d);
    } else if (!was && on) {
        idx = ohacp_dev_pick_pref(d, r->floor, 1);
        if (idx < 0) {
            ohacp_dev_rec_state_event(d, OHACP_RECREASON_ERROR);
            return;
        }
        reason = (old->state == OHACP_CALL_ACTIVE || old->state == OHACP_CALL_HELD) &&
                         r->next_segment > 0u
                     ? OHACP_SEGSTART_ROUTE_RETURN
                     : OHACP_SEGSTART_CALL_START;
        r->state = OHACP_RECSTATE_CAPTURING;
        ohacp_dev_rec_state_event(d, OHACP_RECREASON_CALL_START);
        ohacp_dev_lock(d);
        ohacp_dev_seg_switch(d, OHACP_DEV_NO_REASON, reason, (uint8_t)idx, NULL, 0);
        ohacp_dev_unlock(d);
    } else if (!on && d->call.state == OHACP_CALL_IDLE && old->state != OHACP_CALL_IDLE &&
               (r->flags & 1u)) {
        ohacp_dev_rec_finish(d, OHACP_SEGEND_CALL_END, OHACP_RECREASON_CALL_END, NULL);
    }
}

void ohacp_dev_rec_poll(ohacp_dev_t *d, uint32_t now)
{
    ohacp_dev_rec_t *r = &d->rec;
    if (ohacp_dev_is_secondary(d)) {
        return; /* the state only follows the primary's */
    }
    if (r->state != OHACP_RECSTATE_STOPPED && r->controller == 0u && !r->by_policy &&
        (uint32_t)(now - r->no_ctl_since_ms) >= OHACP_DEV_NO_CTL_STOP_MS) {
        ohacp_dev_rec_finish(d, OHACP_SEGEND_RECORDING_STOP, OHACP_RECREASON_NO_CONTROLLER_TIMEOUT,
                             NULL);
        return;
    }
    ohacp_dev_auto_poll(d);
    ohacp_dev_number_poll(d);
    ohacp_dev_lock(d);
    ohacp_dev_live_poll(d, now);
    ohacp_dev_unlock(d);
}
