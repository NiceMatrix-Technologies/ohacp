/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Authentication, sessions and request authentication (spec 6.4, 6.5, 6.7). */
#include <string.h>

#include "../core/ohacp_dev_priv.h"

#include "ohacp/ohacp_auth.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

#define CHAL_BODY_LEN (1u + OHACP_NONCE_LEN)
#define PROVE_BODY_LEN (1u + OHACP_AUTH_MAC_LEN)
#define NO_SLOT 0xFFu

static int locked(ohacp_dev_t *d)
{
    return d->locked && (int32_t)(ohacp_dev_now(d) - d->lock_until_ms) < 0;
}

static uint8_t slot_of(const ohacp_dev_t *d, uint8_t binding_id)
{
    if (binding_id == 0u || binding_id > OHACP_CFG_BIND_SLOTS ||
        !d->bindings[binding_id - 1u].used) {
        return NO_SLOT;
    }
    return (uint8_t)(binding_id - 1u);
}

static void derive(const ohacp_dev_t *d, uint8_t mac_d[8], uint8_t mac_c[8], uint8_t sk[16])
{
    uint8_t ctx[OHACP_AUTH_CTX_LEN];
    ohacp_auth_ctx(ctx, d->chal_binding, d->nonce_c, d->nonce_d, d->cfg.device_id);
    ohacp_auth_derive(d->bindings[d->chal_slot].key, ctx, mac_d, mac_c, sk);
}

void ohacp_dev_auth_challenge(ohacp_dev_t *d, const ohacp_req_t *q)
{
    uint8_t body[OHACP_NONCE_LEN + OHACP_AUTH_MAC_LEN];
    if (locked(d)) {
        ohacp_dev_respond(d, q, OHACP_ST_BUSY, NULL, 0);
        return;
    }
    if (!ohacp_dev_check_body(d, q, CHAL_BODY_LEN, NULL, 0)) {
        return;
    }
    d->chal_binding = q->body[0];
    d->chal_slot = slot_of(d, d->chal_binding);
    memcpy(d->nonce_c, q->body + 1, OHACP_NONCE_LEN);
    d->port.random(d->port.user, d->nonce_d, OHACP_NONCE_LEN);
    memcpy(body, d->nonce_d, OHACP_NONCE_LEN);
    if (d->chal_slot != NO_SLOT) {
        derive(d, body + OHACP_NONCE_LEN, NULL, NULL);
    } else { /* unknown binding: indistinguishable answer (spec 6.4) */
        d->port.random(d->port.user, body + OHACP_NONCE_LEN, OHACP_AUTH_MAC_LEN);
    }
    d->chal_valid = 1;
    ohacp_dev_respond(d, q, OHACP_ST_OK, body, sizeof body);
}

static ohacp_dev_session_t *new_session(ohacp_dev_t *d, uint8_t slot)
{
    uint8_t i, j;
    ohacp_dev_session_t *s = NULL;
    for (i = 0; i < OHACP_CFG_MAX_SESSIONS; i++) { /* same binding: the old session ends */
        if (d->sessions[i].active && d->sessions[i].slot == slot) {
            ohacp_dev_session_end(d, &d->sessions[i], OHACP_SESSEND_REPLACED);
        }
    }
    for (i = 0; i < OHACP_CFG_MAX_SESSIONS && s == NULL; i++) {
        if (!d->sessions[i].active) {
            s = &d->sessions[i];
        }
    }
    if (s == NULL) {
        return NULL;
    }
    for (;;) { /* next free non-zero session number */
        int used = 0;
        d->next_session = (uint8_t)(d->next_session + 1u);
        if (d->next_session == 0u) {
            continue;
        }
        for (j = 0; j < OHACP_CFG_MAX_SESSIONS; j++) {
            used |= d->sessions[j].active && d->sessions[j].id == d->next_session;
        }
        if (!used) {
            break;
        }
    }
    memset(s, 0, sizeof *s);
    s->id = d->next_session;
    s->slot = slot;
    s->permissions = d->bindings[slot].permissions;
    return s;
}

void ohacp_dev_auth_prove(ohacp_dev_t *d, const ohacp_req_t *q)
{
    uint8_t mac_c[OHACP_AUTH_MAC_LEN], sk[16], body[2];
    ohacp_dev_session_t *s;
    int ok;
    if (locked(d)) {
        ohacp_dev_respond(d, q, OHACP_ST_BUSY, NULL, 0);
        return;
    }
    if (!ohacp_dev_check_body(d, q, PROVE_BODY_LEN, NULL, 0)) {
        return;
    }
    if (!d->chal_valid || q->body[0] != d->chal_binding) {
        ohacp_dev_respond(d, q, OHACP_ST_BAD_STATE, NULL, 0);
        return;
    }
    d->chal_valid = 0;
    ok = 0;
    if (d->chal_slot != NO_SLOT) {
        derive(d, NULL, mac_c, sk);
        ok = ohacp_ct_equal(mac_c, q->body + 1, OHACP_AUTH_MAC_LEN);
    }
    if (!ok) {
        if (++d->auth_fails >= OHACP_DEV_AUTH_FAILS_LOCK) {
            d->auth_fails = 0;
            d->locked = 1;
            d->lock_until_ms = ohacp_dev_now(d) + OHACP_DEV_LOCK_MS;
        }
        ohacp_dev_respond(d, q, OHACP_ST_AUTH_FAILED, NULL, 0);
        memset(sk, 0, sizeof sk);
        return;
    }
    d->auth_fails = 0;
    s = new_session(d, d->chal_slot);
    if (s == NULL) {
        ohacp_dev_respond(d, q, OHACP_ST_NO_RESOURCES, NULL, 0);
    } else {
        ohacp_aes128_init(&s->sk, sk);
        s->active = 1;
        body[0] = s->id;
        body[1] = s->permissions;
        ohacp_dev_respond(d, q, OHACP_ST_OK, body, sizeof body);
    }
    memset(sk, 0, sizeof sk);
}

ohacp_dev_session_t *ohacp_dev_auth_request(ohacp_dev_t *d, const ohacp_req_t *q, const uint8_t *msg,
                                            size_t len)
{
    uint8_t i;
    ohacp_dev_session_t *s = NULL;
    for (i = 0; i < OHACP_CFG_MAX_SESSIONS && s == NULL; i++) {
        if (d->sessions[i].active && d->sessions[i].id == q->session) {
            s = &d->sessions[i];
        }
    }
    if (s == NULL) {
        ohacp_dev_respond(d, q, OHACP_ST_NOT_AUTHENTICATED, NULL, 0);
        return NULL;
    }
    if (ohacp_req_verify(&s->sk, &s->last, msg, len) != OHACP_OK) {
        ohacp_dev_respond(d, q, OHACP_ST_AUTH_FAILED, NULL, 0);
        if (++s->fails >= OHACP_DEV_REQ_FAILS_END) {
            ohacp_dev_session_end(d, s, OHACP_SESSEND_AUTH_FAILURES);
        }
        return NULL;
    }
    s->fails = 0;
    return s;
}

void ohacp_dev_session_end(ohacp_dev_t *d, ohacp_dev_session_t *s, uint8_t reason)
{
    uint8_t body[2];
    if (!s->active) {
        return;
    }
    body[0] = s->id;
    body[1] = reason;
    memset(s, 0, sizeof *s);
    ohacp_dev_rec_session_gone(d, body[0], 1);
    ohacp_dev_fetch_session_gone(d, body[0]);
    ohacp_dev_event(d, OHACP_EV_SESSION_ENDED, body[0], body, sizeof body);
}

void ohacp_dev_sessions_drop(ohacp_dev_t *d)
{
    uint8_t i;
    for (i = 0; i < OHACP_CFG_MAX_SESSIONS; i++) {
        if (d->sessions[i].active) {
            ohacp_dev_rec_session_gone(d, d->sessions[i].id, 0);
        }
    }
    memset(d->sessions, 0, sizeof d->sessions);
}

ohacp_dev_session_t *ohacp_dev_session_by_id(ohacp_dev_t *d, uint8_t id)
{
    uint8_t i;
    for (i = 0; i < OHACP_CFG_MAX_SESSIONS && id != 0u; i++) {
        if (d->sessions[i].active && d->sessions[i].id == id) {
            return &d->sessions[i];
        }
    }
    return NULL;
}

void ohacp_dev_auth_poll(ohacp_dev_t *d, uint32_t now)
{
    if (d->locked && (int32_t)(now - d->lock_until_ms) >= 0) {
        d->locked = 0;
    }
}
