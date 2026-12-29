/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Automatic call recording (spec 5.9 SET_CAPTURE_POLICY, AUTO_CAPTURE): the policy is kept
 * through the platform's setting callbacks; when call audio comes to the device and no recording
 * is running, the device starts one by itself (no controller) and announces it with
 * RECORDING_STATE reason AUTO_POLICY. Stored blob: version u8 (1), policy u8, then the
 * START_RECORDING body (retention, flags, preferences).
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"
#include "ohacp/ohacp_tlv.h"

#if OHACP_DEV_AUTO

#define BLOB_VERSION 1u
#define BLOB_MAX     (2u + 3u + OHACP_STREAM_CONFIG_LEN * OHACP_PREFS_MAX)

int ohacp_dev_auto_available(const ohacp_dev_t *d)
{
    return d->port.setting_load != NULL && d->port.setting_store != NULL &&
           (d->cfg.features & OHACP_FEAT_AUTO_CAPTURE) != 0u &&
           (d->cfg.features & (OHACP_FEAT_SPOOL | OHACP_FEAT_OFFLINE)) != 0u;
}

/* Parses a policy (policy u8 + START_RECORDING body); 0 if valid. */
static int parse(const ohacp_dev_t *d, const uint8_t *p, size_t len, uint8_t *on,
                 ohacp_start_req_t *req)
{
    if (len < 1u || p[0] > 1u) {
        return -1;
    }
    *on = p[0];
    if (!*on) {
        memset(req, 0, sizeof *req);
        return 0;
    }
    if (ohacp_start_req_read(p + 1, len - 1u, req) != OHACP_OK ||
        len != 4u + OHACP_STREAM_CONFIG_LEN * req->count ||
        (req->retention != OHACP_RETAIN_SPOOL && req->retention != OHACP_RETAIN_ARCHIVE)) {
        return -1;
    }
    (void)d;
    return 0;
}

void ohacp_dev_policy_load(ohacp_dev_t *d)
{
    uint8_t blob[BLOB_MAX];
    int n;
    d->rec.policy_on = 0;
    if (!ohacp_dev_auto_available(d)) {
        return;
    }
    n = d->port.setting_load(d->port.user, OHACP_SETTING_CAPTURE_POLICY, blob, sizeof blob);
    if (n >= 2 && blob[0] == BLOB_VERSION &&
        parse(d, blob + 1, (size_t)n - 1u, &d->rec.policy_on, &d->rec.policy) != 0) {
        d->rec.policy_on = 0; /* unreadable: stays off */
    }
}

void ohacp_dev_policy_clear(ohacp_dev_t *d)
{
    static const uint8_t off[2] = {BLOB_VERSION, 0};
    if (ohacp_dev_auto_available(d) && d->rec.policy_on) {
        (void)d->port.setting_store(d->port.user, OHACP_SETTING_CAPTURE_POLICY, off, sizeof off);
    }
    d->rec.policy_on = 0;
}

/* CAPTURE_POLICY of GET_STATUS and of the event: policy, retention (0 when off). */
static void policy_body(const ohacp_dev_t *d, uint8_t body[2])
{
    body[0] = d->rec.policy_on;
    body[1] = d->rec.policy_on ? d->rec.policy.retention : 0u;
}

void ohacp_dev_policy_tlv(const ohacp_dev_t *d, ohacp_wr_t *w)
{
    uint8_t body[2];
    if (ohacp_dev_auto_available(d)) {
        policy_body(d, body);
        ohacp_tlv_put(w, OHACP_TLV_CAPTURE_POLICY, 0, body, sizeof body);
    }
}

/* Tells the clients when the policy is not what it was. */
static void changed(ohacp_dev_t *d, uint8_t was_on, uint8_t was_retention)
{
    uint8_t body[2];
    policy_body(d, body);
    if (body[0] != was_on || (body[0] != 0u && body[1] != was_retention)) {
        ohacp_dev_event(d, OHACP_EV_CAPTURE_POLICY, 0, body, sizeof body);
    }
}

int ohacp_dev_policy_sync(ohacp_dev_t *d, const uint8_t *p, size_t len)
{
    const uint8_t was_on = d->rec.policy_on, was_retention = d->rec.policy.retention;
    if (!ohacp_dev_auto_available(d)) {
        return 0;
    }
    if (len == 0u) {
        ohacp_dev_policy_clear(d);
    } else {
        if (len > BLOB_MAX || d->port.setting_store(d->port.user, OHACP_SETTING_CAPTURE_POLICY, p, (uint16_t)len) != 0) {
            return -1;
        }
        ohacp_dev_policy_load(d);
    }
    changed(d, was_on, was_retention);
    return 0;
}

void ohacp_dev_set_capture_policy(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s)
{
    uint8_t blob[BLOB_MAX], on, was_on = d->rec.policy_on, was_retention = d->rec.policy.retention;
    ohacp_start_req_t req;
    int st;
    if (!ohacp_dev_auto_available(d)) {
        ohacp_dev_respond(d, q, OHACP_ST_UNSUPPORTED, NULL, 0);
        return;
    }
    if ((s->permissions & OHACP_PERM_CONFIGURE) == 0u) {
        ohacp_dev_respond(d, q, OHACP_ST_NOT_PERMITTED, NULL, 0);
        return;
    }
    if (q->body_len + 1u > sizeof blob || parse(d, q->body, q->body_len, &on, &req) != 0) {
        ohacp_dev_respond(d, q, OHACP_ST_INVALID_PARAM, NULL, 0);
        return;
    }
    if (on && (st = ohacp_dev_rec_admit(d, req.retention)) == OHACP_ST_UNSUPPORTED) {
        ohacp_dev_respond(d, q, OHACP_ST_UNSUPPORTED, NULL, 0); /* retention not available */
        return;
    }
    blob[0] = BLOB_VERSION;
    memcpy(blob + 1, q->body, q->body_len);
    if (d->port.setting_store(d->port.user, OHACP_SETTING_CAPTURE_POLICY, blob,
                              (uint16_t)(q->body_len + 1u)) != 0) {
        ohacp_dev_respond(d, q, OHACP_ST_INTERNAL_ERROR, NULL, 0);
        return;
    }
    d->rec.policy_on = on;
    d->rec.policy = req;
    ohacp_dev_tws_changed(d, 1u << OHACP_DEV_TWS_POLICY);
    ohacp_dev_respond(d, q, OHACP_ST_OK, NULL, 0);
    changed(d, was_on, was_retention);
}

/* Someone could read the recording (spec 6.9: access set at creation). */
static int has_reader(const ohacp_dev_t *d)
{
    uint8_t i;
    for (i = 0; i < OHACP_CFG_BIND_SLOTS; i++) {
        if (d->bindings[i].used && (d->bindings[i].permissions & OHACP_PERM_STORAGE) != 0u) {
            return 1;
        }
    }
    return 0;
}

void ohacp_dev_auto_call(ohacp_dev_t *d)
{
    ohacp_start_req_t req;
    int chosen;
    d->rec.auto_wait = 0;
    if (!d->rec.policy_on || d->rec.auto_done || d->rec.state != OHACP_RECSTATE_STOPPED || !has_reader(d)) {
        return; /* off, this call had its recording, already recording, or nobody could read it */
    }
    if (ohacp_dev_rec_admit(d, d->rec.policy.retention) != OHACP_ST_OK) {
        /* No room, or the previous recording is still being sent: tried again while the call
         * lasts (ohacp_dev_auto_poll), a late start is better than no recording. */
        d->rec.auto_wait = 1;
        return;
    }
    req = d->rec.policy;
    req.flags |= 0x01u; /* STOP_AT_CALL_END: one recording per call (spec 5.9) */
    if ((chosen = ohacp_dev_rec_open(d, &req, 0)) < 0) {
        ohacp_dev_rec_state_event(d, OHACP_RECREASON_ERROR);
        return;
    }
    ohacp_dev_rec_state_event(d, OHACP_RECREASON_AUTO_POLICY);
    ohacp_dev_rec_first_segment(d, chosen);
}

/* A recording that ends before its call was stopped, most likely by the user: when call audio comes
 * back (from the phone, from hold, or on the other earbud) that is not the start of a call. */
void ohacp_dev_auto_ended(ohacp_dev_t *d, uint8_t state_reason)
{
    if (state_reason != OHACP_RECREASON_CALL_END &&
        (d->call.state == OHACP_CALL_ACTIVE || d->call.state == OHACP_CALL_HELD || ohacp_dev_tws_resuming(d))) {
        d->rec.auto_done = 1;
    }
}

void ohacp_dev_auto_call_state(ohacp_dev_t *d, uint8_t old_state)
{
    uint8_t s = d->call.state;
    if (ohacp_dev_is_secondary(d)) {
        return; /* the primary knows whether the call goes on; the call only left this earbud */
    }
    if (s == OHACP_CALL_IDLE ||
        (old_state == OHACP_CALL_IDLE && (s == OHACP_CALL_INCOMING || s == OHACP_CALL_OUTGOING))) {
        d->rec.auto_done = 0; /* the call is over, or a new one begins on the new primary */
    }
}

void ohacp_dev_auto_poll(ohacp_dev_t *d)
{
    if (!d->rec.auto_wait) {
        return;
    }
    if (d->rec.audio_on && d->rec.state == OHACP_RECSTATE_STOPPED) {
        ohacp_dev_auto_call(d);
    } else {
        d->rec.auto_wait = 0; /* the call ended, or a client started a recording */
    }
}

#else

int ohacp_dev_auto_available(const ohacp_dev_t *d)
{
    (void)d;
    return 0;
}

void ohacp_dev_policy_load(ohacp_dev_t *d)
{
    (void)d;
}

void ohacp_dev_policy_clear(ohacp_dev_t *d)
{
    (void)d;
}

void ohacp_dev_policy_tlv(const ohacp_dev_t *d, ohacp_wr_t *w)
{
    (void)d;
    (void)w;
}

int ohacp_dev_policy_sync(ohacp_dev_t *d, const uint8_t *p, size_t len)
{
    (void)d;
    (void)p;
    (void)len;
    return 0;
}

void ohacp_dev_auto_call(ohacp_dev_t *d)
{
    (void)d;
}

void ohacp_dev_auto_poll(ohacp_dev_t *d)
{
    (void)d;
}

#endif /* OHACP_DEV_AUTO */
