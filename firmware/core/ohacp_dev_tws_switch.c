/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * A recording across an earbud role switch (spec 5.8, ADR-0017). The old primary closes its segment
 * and keeps the audio it captured; the new one opens the next segment of the same recording as soon
 * as call audio is on it. Its frame numbers skip the time in between, so the missing audio is a gap
 * of the right length and no number is used twice.
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

#if OHACP_CFG_TWS

#define STATE_EVERY_MS  1000u  /* while capturing, for a switch without warning */
#define PREPARE_MS      300u   /* longest wait for the live sender before a switch */
#define FLUSH_END_MS    2000u  /* the announced switch did not come */
#define RESUME_MS       30000u /* spec 5.8: call audio reaches the new primary, or the call is over */
/* Without the exact position: covers what the other earbud captured after its last message
 * was written. The gap is reported longer by this much. */
#define MARGIN_MS       500u
#define MARGIN_SEGMENTS 4u

static uint8_t slots_in_use(const ohacp_dev_t *d)
{
    uint8_t i, m = 0;
    for (i = 0; i < OHACP_CFG_BIND_SLOTS; i++) {
        m = (uint8_t)(m | (d->bindings[i].used ? 1u << i : 0u));
    }
    return m;
}

int ohacp_dev_tws_prepare(ohacp_dev_t *d)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_dev_tws_t *t = &d->tws;
    uint32_t now = ohacp_dev_now(d);
    int waiting;
    if (t->role != OHACP_TWS_PRIMARY || !r->capturing || r->controller == 0u) {
        return 1;
    }
    if (!t->flush) {
        t->flush = 1;
        t->flush_ms = now;
    }
    ohacp_dev_lock(d);
    waiting = r->ring.used > 0u || r->live_active;
    ohacp_dev_unlock(d);
    return !waiting || (uint32_t)(now - t->flush_ms) >= PREPARE_MS;
}

void ohacp_dev_tws_hand_over(ohacp_dev_t *d)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_dev_tws_t *t = &d->tws;
    const ohacp_dev_srec_t *e;
    uint8_t i;
    t->flush = 0;
    t->known = 1;
    if (r->state == OHACP_RECSTATE_STOPPED || t->resume) { /* resume: it was still the other's */
        t->resume = 0;
        t->tell_exact = t->exact;
        return;
    }
    ohacp_dev_lock(d);
    t->cap = r->capturing;
    if (r->capturing) {
        ohacp_dev_seg_switch(d, OHACP_SEGEND_TWS_SWITCH, OHACP_DEV_NO_REASON, 0, NULL, 0);
    }
    r->state = OHACP_RECSTATE_ARMED;
    for (i = 0; i < OHACP_DEV_TRACKS; i++) {
        t->seq[i] = r->tracks[i].cap_seq;
    }
    e = ohacp_dev_store_cur(d);
    t->access = e != NULL ? e->access : 0u;
    t->start_utc_s = e != NULL ? ohacp_dev_clock_start(e) : 0u;
    ohacp_dev_unlock(d);
    t->tell_exact = 1;
    t->exact = 0; /* for this earbud, should it take over again: the other one goes on */
    t->at_ms = ohacp_dev_now(d);
}

#if OHACP_DEV_SPOOL
/* A part of this recording is closed on this earbud (it was restarted since): nothing can be added
 * to it. */
static int closed_here(const ohacp_dev_t *d, uint32_t id)
{
    uint8_t i;
    for (i = 0; i < OHACP_DEV_SREC_N; i++) {
        if (i != d->rec.rslot && ohacp_dev_store_visible(&d->rec.srec[i]) && d->rec.srec[i].id == id) {
            return 1;
        }
    }
#if OHACP_DEV_ARCHIVE
    for (i = 0; i < OHACP_CFG_ARCHIVE_RECORDINGS; i++) {
        if (ohacp_dev_idx_visible(&d->rec.aidx[i]) && d->rec.aidx[i].id == id) {
            return 1;
        }
    }
#endif
    return 0;
}

/* The same call as a new recording. */
static void start_anew(ohacp_dev_t *d)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_start_req_t req;
    uint8_t by_policy = r->by_policy;
    int chosen;
    req.retention = r->retention;
    req.flags = r->flags;
    req.count = r->npref;
    memcpy(req.prefs, r->prefs, sizeof req.prefs);
    ohacp_dev_tws_finish_here(d);
    if (ohacp_dev_rec_admit(d, req.retention) != OHACP_ST_OK || (chosen = ohacp_dev_rec_open(d, &req, 0)) < 0) {
        ohacp_dev_rec_state_event(d, OHACP_RECREASON_ERROR);
        return;
    }
    r->by_policy = by_policy;
    ohacp_dev_rec_state_event(d, OHACP_RECREASON_AUTO_POLICY);
    ohacp_dev_rec_first_segment(d, chosen);
}
#endif

/* Call audio is on this earbud, now the primary: opens the next segment. */
static void go_on(ohacp_dev_t *d)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_dev_tws_t *t = &d->tws;
    uint32_t now = ohacp_dev_now(d), skip = 0;
    int idx = ohacp_dev_pick_pref(d, r->floor, 1), room;
    uint8_t i;
    t->resume = 0;
    if (idx < 0) {
        ohacp_dev_tws_finish_here(d);
        ohacp_dev_rec_state_event(d, OHACP_RECREASON_ERROR);
        return;
    }
#if OHACP_DEV_SPOOL
    if (closed_here(d, r->id)) {
        start_anew(d);
        return;
    }
#endif
    if (t->cap) { /* the time nobody captured, in frames (rounded up) */
        uint32_t ms = (uint32_t)(now - t->at_ms) + (t->exact ? 0u : MARGIN_MS);
        skip = ms * 10u / (ohacp_duration_us(r->prefs[idx].duration) / 100u) + 1u;
    }
    /* outside the lock: may move a closed recording to the compact index */
    room = OHACP_DEV_SPOOL && r->rslot == OHACP_DEV_NO_SLOT && r->retention != OHACP_RETAIN_LIVE &&
           (r->retention != OHACP_RETAIN_ARCHIVE || ohacp_dev_archive_ready(d)) && ohacp_dev_store_free_slot(d) >= 0;
    ohacp_dev_lock(d);
    memset(r->tracks, 0, sizeof r->tracks);
    for (i = 0; i < OHACP_DEV_TRACKS; i++) { /* a track not used so far still starts at 0 */
        int used = t->seq[i] > 0u || i < ohacp_dev_layout_tracks(r->prefs[idx].layout);
        r->tracks[i].cap_seq = t->seq[i] + (used ? skip : 0u);
        r->tracks[i].send_seq = r->tracks[i].cap_seq;
    }
    if (!t->exact) {
        r->next_segment = (uint16_t)(r->next_segment + MARGIN_SEGMENTS);
    }
    if (room && ohacp_dev_store_create(d) >= 0) {
        ohacp_dev_srec_t *e = ohacp_dev_store_cur(d);
        e->access = (uint8_t)(t->access & slots_in_use(d)); /* the recording's, not this moment's */
        e->start_utc_s = t->start_utc_s; /* the other earbud's; 0 is final here */
        e->start_local = 0;
    }
    if (r->rslot != OHACP_DEV_NO_SLOT) {
        r->srec[r->rslot].acked = 0;
    }
    r->state = OHACP_RECSTATE_CAPTURING;
    r->no_ctl_since_ms = now;
    t->cap = 0;
    ohacp_dev_unlock(d);
    ohacp_dev_rec_state_event(d, OHACP_RECREASON_CALL_START);
    ohacp_dev_lock(d);
    ohacp_dev_seg_switch(d, OHACP_DEV_NO_REASON, OHACP_SEGSTART_TWS_SWITCH, (uint8_t)idx, NULL, 0);
    ohacp_dev_unlock(d);
}

void ohacp_dev_tws_take_over(ohacp_dev_t *d)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_dev_tws_t *t = &d->tws;
    uint32_t now = ohacp_dev_now(d);
    t->flush = 0;
    if (r->state == OHACP_RECSTATE_STOPPED) {
        if (!t->link && (uint32_t)(now - t->at_ms) >= RESUME_MS) {
            ohacp_dev_auto_done_set(d, 0); /* apart for long: this may be another call */
        }
        t->resume_ms = now;
        if (r->audio_on && !t->known) { /* the other earbud never told what it was doing */
            ohacp_dev_auto_call(d);
        }
        return;
    }
    if (!t->link && (uint32_t)(now - t->at_ms) >= RESUME_MS) {
        ohacp_dev_tws_finish_here(d); /* apart for long: this may still be the other earbud's recording */
        return;
    }
    r->no_ctl_since_ms = now;
    t->resume = 1;
    t->resume_ms = now;
    if (r->audio_on) {
        go_on(d);
    }
}

int ohacp_dev_tws_call(ohacp_dev_t *d, int on)
{
    ohacp_dev_tws_t *t = &d->tws;
    if (t->role == OHACP_TWS_SECONDARY) {
        return 1; /* the primary records */
    }
    if (d->rec.state == OHACP_RECSTATE_STOPPED) {
        t->resume = 0; /* the client stopped it while the call was on its way */
    }
    if (!t->resume) {
        return 0;
    }
    if (on) {
        go_on(d);
        return 1;
    }
    if (d->call.state == OHACP_CALL_IDLE) {
        t->resume = 0; /* the call is over: as after any call */
    }
    return 0;
}

void ohacp_dev_tws_rec_poll(ohacp_dev_t *d, uint32_t now)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_dev_tws_t *t = &d->tws;
    if (t->role != OHACP_TWS_PRIMARY) {
        return;
    }
    if (t->flush && (uint32_t)(now - t->flush_ms) >= FLUSH_END_MS) {
        t->flush = 0;
    }
    if (t->resume && (uint32_t)(now - t->resume_ms) >= RESUME_MS) {
        t->resume = 0;
        if (t->cap && (r->flags & 1u) != 0u) { /* STOP_AT_CALL_END */
            ohacp_dev_tws_finish_here(d);
        }
        t->cap = 0;
    }
    if (ohacp_dev_auto_done(d) && d->call.state == OHACP_CALL_IDLE &&
        (uint32_t)(now - t->resume_ms) >= RESUME_MS) {
        ohacp_dev_auto_done_set(d, 0); /* the call did not come to this earbud: it is over */
    }
    if (!t->resume && (r->state != t->sent_state || r->id != t->sent_id || r->next_segment != t->sent_segment ||
                       ohacp_dev_auto_done(d) != t->sent_done ||
                       (r->capturing && (uint32_t)(now - t->sent_ms) >= STATE_EVERY_MS))) {
        ohacp_dev_tws_send_rec(d);
    }
}

int ohacp_dev_tws_call_elsewhere(const ohacp_dev_t *d)
{
    return d->tws.role == OHACP_TWS_SECONDARY && d->tws.link && d->tws.cap &&
           d->rec.state != OHACP_RECSTATE_STOPPED;
}

#endif /* OHACP_CFG_TWS */
