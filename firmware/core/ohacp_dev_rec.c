/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Recording requests (spec 5.1-5.3, 5.7, 5.9): start, stop, configuration, control, time. */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

/* Common checks for 0x20-0x22: RECORD permission and control ownership. */
static int may_control(ohacp_dev_t *d, const ohacp_req_t *q, const ohacp_dev_session_t *s)
{
    if ((s->permissions & OHACP_PERM_RECORD) == 0u) {
        ohacp_dev_respond(d, q, OHACP_ST_NOT_PERMITTED, NULL, 0);
        return 0;
    }
    if (d->rec.controller != 0u && d->rec.controller != s->id) {
        ohacp_dev_respond(d, q, OHACP_ST_CONTROLLED_BY_OTHER, NULL, 0);
        return 0;
    }
    return 1;
}

int ohacp_dev_rec_admit(ohacp_dev_t *d, uint8_t retention)
{
    ohacp_dev_rec_t *r = &d->rec;
    if ((retention == OHACP_RETAIN_ARCHIVE &&
         (!ohacp_dev_archive_ready(d) || (d->cfg.features & OHACP_FEAT_OFFLINE) == 0u)) ||
        (retention == OHACP_RETAIN_SPOOL &&
         (!OHACP_DEV_SPOOL || (d->cfg.features & OHACP_FEAT_SPOOL) == 0u)) ||
        retention > OHACP_RETAIN_ARCHIVE) {
        return OHACP_ST_UNSUPPORTED; /* ARCHIVE needs flash storage */
    }
#if OHACP_DEV_ARCHIVE
    if (retention == OHACP_RETAIN_ARCHIVE && !ohacp_archive_has_free(&r->arc)) {
        return OHACP_ST_STORAGE_FULL; /* spec 5.4 */
    }
#endif
    if (retention != OHACP_RETAIN_LIVE && ohacp_dev_store_free_slot(d) < 0) {
        return OHACP_ST_NO_RESOURCES; /* earlier ones not yet fetched */
    }
    if (r->tq_len > 0u || r->ring.used > 0u) {
        return OHACP_ST_BUSY; /* previous recording still draining */
    }
    return OHACP_ST_OK;
}

int ohacp_dev_rec_open(ohacp_dev_t *d, const ohacp_start_req_t *req, uint8_t controller)
{
    int on = ohacp_dev_audio_on(&d->call), chosen;
    memcpy(d->rec.prefs, req->prefs, sizeof req->prefs);
    d->rec.npref = req->count;
    chosen = ohacp_dev_pick_pref(d, 0, on);
    if (chosen >= 0) {
        ohacp_dev_rec_begin(d, req, controller, on);
    }
    return chosen;
}

void ohacp_dev_rec_begin(ohacp_dev_t *d, const ohacp_start_req_t *req, uint8_t controller, int capturing)
{
    ohacp_dev_rec_t *r = &d->rec;
    uint32_t id = ohacp_dev_rec_id_new(d); /* outside the lock: may write a setting */
    ohacp_dev_lock(d);
    memcpy(r->prefs, req->prefs, sizeof req->prefs);
    r->npref = req->count;
    memset(r->tracks, 0, sizeof r->tracks);
    r->id = id;
    ohacp_dev_number_start(d);
    r->retention = req->retention;
    r->flags = req->flags;
    r->floor = 0;
    r->next_segment = 0;
    r->send_valid = 0;
    r->downgraded = 0;
    r->congested = 0;
    r->buf_reported = 0;
    r->audio_on = (uint8_t)ohacp_dev_audio_on(&d->call);
    r->controller = controller;
    r->by_policy = controller == 0u;
    r->no_ctl_since_ms = ohacp_dev_now(d);
    r->state = capturing ? OHACP_RECSTATE_CAPTURING : OHACP_RECSTATE_ARMED;
    r->rslot = OHACP_DEV_NO_SLOT;
    if (req->retention != OHACP_RETAIN_LIVE) {
        (void)ohacp_dev_store_create(d); /* a free slot was checked by ohacp_dev_rec_admit */
    }
    ohacp_dev_unlock(d);
}

/* Opens the first segment when call audio is already on (after the state event). */
void ohacp_dev_rec_first_segment(ohacp_dev_t *d, int chosen)
{
    if (d->rec.state == OHACP_RECSTATE_CAPTURING) {
        ohacp_dev_lock(d);
        ohacp_dev_seg_switch(d, OHACP_DEV_NO_REASON, OHACP_SEGSTART_RECORDING_START, (uint8_t)chosen,
                             NULL, 0);
        ohacp_dev_unlock(d);
    }
}

void ohacp_dev_start_recording(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_start_req_t req;
    uint8_t body[5], ctl_changed;
    int chosen, st;
    if (!may_control(d, q, s)) {
        return;
    }
    if (ohacp_start_req_read(q->body, q->body_len, &req) != OHACP_OK) {
        ohacp_dev_respond(d, q, OHACP_ST_INVALID_PARAM, NULL, 0);
        return;
    }
    if (!ohacp_dev_check_body(d, q, 3u + 6u * req.count, NULL, 0)) {
        return;
    }
    if (r->state != OHACP_RECSTATE_STOPPED) {
        if (r->controller != s->id) {
            ohacp_dev_respond(d, q, OHACP_ST_BAD_STATE, NULL, 0);
            return;
        }
        ohacp_put_u32(body, r->id); /* idempotent repeat (spec 5.1) */
        body[4] = r->capturing ? r->cap.pref : r->floor;
        ohacp_dev_respond(d, q, OHACP_ST_OK, body, sizeof body);
        return;
    }
    if ((st = ohacp_dev_rec_admit(d, req.retention)) != OHACP_ST_OK) {
        ohacp_dev_respond(d, q, (uint8_t)st, NULL, 0);
        return;
    }
    ctl_changed = r->controller != s->id;
    if ((chosen = ohacp_dev_rec_open(d, &req, s->id)) < 0) {
        ohacp_dev_respond(d, q, OHACP_ST_NO_SUPPORTED_CONFIG, NULL, 0);
        return;
    }
    ohacp_put_u32(body, r->id);
    body[4] = (uint8_t)chosen;
    ohacp_dev_respond(d, q, OHACP_ST_OK, body, sizeof body);
    if (ctl_changed) {
        ohacp_dev_control_event(d);
    }
    ohacp_dev_rec_state_event(d, OHACP_RECREASON_CLIENT);
    ohacp_dev_rec_first_segment(d, chosen);
}

void ohacp_dev_stop_recording(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s)
{
    if (!ohacp_dev_check_body(d, q, 4, NULL, 0) || !may_control(d, q, s)) {
        return;
    }
    if (ohacp_get_u32(q->body) != d->rec.id || d->rec.npref == 0u) {
        ohacp_dev_respond(d, q, OHACP_ST_NOT_FOUND, NULL, 0);
    } else if (d->rec.state == OHACP_RECSTATE_STOPPED) {
        ohacp_dev_respond(d, q, OHACP_ST_OK, NULL, 0);
    } else if (ohacp_dev_measuring(d)) { /* has no controller (spec 3.13) */
        ohacp_dev_measure_stop(d, OHACP_SEGEND_RECORDING_STOP, OHACP_RECREASON_CLIENT, q);
    } else if (d->rec.controller != s->id) {
        ohacp_dev_respond(d, q, OHACP_ST_BAD_STATE, NULL, 0); /* acquire control first */
    } else {
        ohacp_dev_rec_finish(d, OHACP_SEGEND_RECORDING_STOP, OHACP_RECREASON_CLIENT, q);
    }
}

void ohacp_dev_set_stream_config(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_set_config_req_t req;
    ohacp_stream_config_t old[OHACP_PREFS_MAX];
    uint8_t oldn = r->npref, chosen;
    int idx;
    if (!may_control(d, q, s)) {
        return;
    }
    if (ohacp_set_config_req_read(q->body, q->body_len, &req) != OHACP_OK) {
        ohacp_dev_respond(d, q, OHACP_ST_INVALID_PARAM, NULL, 0);
        return;
    }
    if (!ohacp_dev_check_body(d, q, 5u + 6u * req.count, NULL, 0)) {
        return;
    }
    if (req.recording_id != r->id || r->npref == 0u) {
        ohacp_dev_respond(d, q, OHACP_ST_NOT_FOUND, NULL, 0);
        return;
    }
    if (r->state == OHACP_RECSTATE_STOPPED || r->controller != s->id) {
        ohacp_dev_respond(d, q, OHACP_ST_BAD_STATE, NULL, 0);
        return;
    }
    memcpy(old, r->prefs, sizeof old);
    memcpy(r->prefs, req.prefs, sizeof req.prefs);
    r->npref = req.count;
    idx = ohacp_dev_pick_pref(d, 0, r->audio_on);
    if (idx < 0) {
        memcpy(r->prefs, old, sizeof old); /* keep the running configuration */
        r->npref = oldn;
        ohacp_dev_respond(d, q, OHACP_ST_NO_SUPPORTED_CONFIG, NULL, 0);
        return;
    }
    chosen = (uint8_t)idx;
    r->floor = chosen;
    ohacp_dev_respond(d, q, OHACP_ST_OK, &chosen, 1);
    if (r->capturing) {
        ohacp_dev_lock(d);
        ohacp_dev_seg_switch(d, OHACP_SEGEND_CONFIG_CHANGE, OHACP_SEGSTART_CLIENT_REQUEST, chosen,
                             NULL, 0);
        ohacp_dev_unlock(d);
    }
}

void ohacp_dev_acquire_control(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s)
{
    if (!ohacp_dev_check_body(d, q, 0, NULL, 0)) {
        return;
    }
    if ((s->permissions & OHACP_PERM_RECORD) == 0u) {
        ohacp_dev_respond(d, q, OHACP_ST_NOT_PERMITTED, NULL, 0);
    } else if (d->rec.controller == s->id) {
        ohacp_dev_respond(d, q, OHACP_ST_OK, NULL, 0);
    } else if (d->rec.controller != 0u || ohacp_dev_measuring(d)) {
        ohacp_dev_respond(d, q, OHACP_ST_CONTROLLED_BY_OTHER, NULL, 0);
    } else {
        ohacp_dev_respond(d, q, OHACP_ST_OK, NULL, 0);
        ohacp_dev_lock(d);
        d->rec.controller = s->id;
        ohacp_dev_unlock(d);
        ohacp_dev_control_event(d);
        ohacp_dev_lock(d);
        ohacp_dev_attach(d, s->id); /* SEGMENT_STARTED again, then POSITION (spec 5.7, 5.8) */
        ohacp_dev_unlock(d);
        ohacp_dev_number_tell(d, s->id);
    }
}

void ohacp_dev_release_control(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s)
{
    if (!ohacp_dev_check_body(d, q, 0, NULL, 0)) {
        return;
    }
    ohacp_dev_respond(d, q, OHACP_ST_OK, NULL, 0);
    ohacp_dev_rec_session_gone(d, s->id, 1);
}

void ohacp_dev_time_sync(ohacp_dev_t *d, const ohacp_req_t *q)
{
    uint8_t body[8];
    uint64_t now = ohacp_dev_now_us(d), utc_ms;
    if (!ohacp_dev_check_body(d, q, 8, NULL, 0)) {
        return;
    }
    utc_ms = (uint64_t)ohacp_get_u32(q->body) | ((uint64_t)ohacp_get_u32(q->body + 4) << 32);
    ohacp_dev_clock_set(d, utc_ms * 1000u);
    ohacp_put_u32(body, (uint32_t)now);
    ohacp_put_u32(body + 4, (uint32_t)(now >> 32));
    ohacp_dev_respond(d, q, OHACP_ST_OK, body, sizeof body);
}
