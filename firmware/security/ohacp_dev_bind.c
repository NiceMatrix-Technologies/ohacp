/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Binding (spec 6.3): BIND_REQUEST, physical confirmation, BIND_RESULT, UNBIND, factory reset.
 * When every slot is used the request fails with NO_BINDING_SLOT: replacing the least recently
 * used binding would need a flash write per authentication to track use.
 */
#include <string.h>

#include "../core/ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

#define PERM_MASK (OHACP_PERM_RECORD | OHACP_PERM_STORAGE | OHACP_PERM_CONFIGURE | OHACP_PERM_ADMIN)

static void rec_encode(const ohacp_dev_binding_t *b, uint8_t rec[OHACP_BINDING_REC_LEN])
{
    rec[0] = 1u;
    rec[1] = b->binding_id;
    rec[2] = b->permissions;
    rec[3] = 0u;
    memcpy(rec + 4, b->key, sizeof b->key);
}

static void rec_decode(const uint8_t *rec, uint8_t slot, ohacp_dev_binding_t *b)
{
    memset(b, 0, sizeof *b);
    if (rec[0] == 1u && rec[1] == (uint8_t)(slot + 1u)) {
        b->used = 1;
        b->binding_id = rec[1];
        b->permissions = (uint8_t)(rec[2] & PERM_MASK);
        memcpy(b->key, rec + 4, sizeof b->key);
    }
}

void ohacp_dev_bindings_load(ohacp_dev_t *d)
{
    uint8_t rec[OHACP_BINDING_REC_LEN], i;
    for (i = 0; i < OHACP_CFG_BIND_SLOTS; i++) {
        if (d->port.binding_load(d->port.user, i, rec) != 0) {
            rec[0] = 0u;
        }
        rec_decode(rec, i, &d->bindings[i]);
    }
    memset(rec, 0, sizeof rec);
}

static void result_event(ohacp_dev_t *d, uint8_t binding_id, uint8_t status, uint8_t perms)
{
    uint8_t body[3];
    body[0] = binding_id;
    body[1] = status;
    body[2] = perms;
    ohacp_dev_event(d, OHACP_EV_BIND_RESULT, 0, body, sizeof body);
}

static int free_slot(const ohacp_dev_t *d)
{
    int i;
    for (i = 0; i < (int)OHACP_CFG_BIND_SLOTS; i++) {
        if (!d->bindings[i].used) {
            return i;
        }
    }
    return -1;
}

void ohacp_dev_bind_request(ohacp_dev_t *d, const ohacp_req_t *q)
{
    static const uint8_t known[] = {OHACP_TLV_CLIENT_NAME};
    if (!ohacp_dev_check_body(d, q, 17, known, sizeof known)) {
        return;
    }
    if (d->bind_active) {
        ohacp_dev_respond(d, q, OHACP_ST_BUSY, NULL, 0);
        return;
    }
    if (free_slot(d) < 0) {
        ohacp_dev_respond(d, q, OHACP_ST_NO_BINDING_SLOT, NULL, 0);
        return;
    }
    memcpy(d->bind_key, q->body, sizeof d->bind_key);
    d->bind_permissions = (uint8_t)(q->body[16] & PERM_MASK);
    d->bind_deadline_ms = ohacp_dev_now(d) + OHACP_DEV_BIND_TIMEOUT_MS;
    d->bind_active = 1;
    ohacp_dev_respond(d, q, OHACP_ST_ACCEPTED, NULL, 0);
#if OHACP_CFG_DEV_MODE
    ohacp_dev_bind_confirm(d, 1);
#else
    d->port.bind_prompt(d->port.user, 1);
#endif
}

static void finish(ohacp_dev_t *d)
{
    d->bind_active = 0;
    memset(d->bind_key, 0, sizeof d->bind_key);
#if !OHACP_CFG_DEV_MODE
    d->port.bind_prompt(d->port.user, 0);
#endif
}

void ohacp_dev_bind_confirm(ohacp_dev_t *d, int accept)
{
    uint8_t rec[OHACP_BINDING_REC_LEN];
    ohacp_dev_binding_t b;
    int slot;
    if (!d->bind_active) {
        return;
    }
    slot = free_slot(d);
    if (!accept || slot < 0) {
        result_event(d, 0, accept ? OHACP_ST_NO_BINDING_SLOT : OHACP_ST_BIND_REJECTED, 0);
        finish(d);
        return;
    }
    b.used = 1;
    b.binding_id = (uint8_t)(slot + 1);
    b.permissions = d->bind_permissions;
    memcpy(b.key, d->bind_key, sizeof b.key);
    rec_encode(&b, rec);
    if (d->port.binding_store(d->port.user, (uint8_t)slot, rec) != 0) {
        result_event(d, 0, OHACP_ST_INTERNAL_ERROR, 0);
    } else {
        d->bindings[slot] = b;
        ohacp_dev_tws_changed(d, 1u << OHACP_DEV_TWS_BINDINGS);
        result_event(d, b.binding_id, OHACP_ST_OK, b.permissions);
    }
    memset(rec, 0, sizeof rec);
    memset(&b, 0, sizeof b);
    finish(d);
}

void ohacp_dev_bind_poll(ohacp_dev_t *d, uint32_t now)
{
    if (d->bind_active && (int32_t)(now - d->bind_deadline_ms) >= 0) {
        result_event(d, 0, OHACP_ST_BIND_REJECTED, 0);
        finish(d);
    }
}

void ohacp_dev_bind_cancel(ohacp_dev_t *d)
{
    if (d->bind_active) {
        finish(d);
    }
}

/* Removes the stored key; a slot that cannot be erased is overwritten with an unused record, so
 * the key does not work again after a reboot. Returns 0, or -1 if it is still stored. */
static int erase_key(ohacp_dev_t *d, uint8_t slot)
{
    static const uint8_t unused[OHACP_BINDING_REC_LEN] = {0};
    return d->port.binding_store(d->port.user, slot, NULL) == 0 ||
                   d->port.binding_store(d->port.user, slot, unused) == 0
               ? 0
               : -1;
}

/* Drops a binding whose key was erased: sessions, pending authentication, recordings. */
static void drop_slot(ohacp_dev_t *d, uint8_t slot, uint8_t rec_reason)
{
    uint8_t i;
    memset(&d->bindings[slot], 0, sizeof d->bindings[slot]);
    for (i = 0; i < OHACP_CFG_MAX_SESSIONS; i++) {
        if (d->sessions[i].active && d->sessions[i].slot == slot) {
            ohacp_dev_session_end(d, &d->sessions[i], OHACP_SESSEND_UNBOUND);
        }
    }
    if (d->chal_valid && d->chal_slot == slot) {
        d->chal_valid = 0;
    }
    ohacp_dev_store_binding_removed(d, slot, rec_reason);
}

void ohacp_dev_unbind(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s)
{
    uint8_t id, slot;
    if (!ohacp_dev_check_body(d, q, 1, NULL, 0)) {
        return;
    }
    id = q->body[0];
    if (id != s->slot + 1u && (s->permissions & OHACP_PERM_ADMIN) == 0u) {
        ohacp_dev_respond(d, q, OHACP_ST_NOT_PERMITTED, NULL, 0); /* also when it does not exist */
        return;
    }
    if (id == 0u || id > OHACP_CFG_BIND_SLOTS || !d->bindings[id - 1u].used) {
        ohacp_dev_respond(d, q, OHACP_ST_NOT_FOUND, NULL, 0);
        return;
    }
    slot = (uint8_t)(id - 1u);
    if (erase_key(d, slot) != 0) { /* never report a key as gone while it is still stored */
        ohacp_dev_respond(d, q, OHACP_ST_INTERNAL_ERROR, NULL, 0);
        return;
    }
    ohacp_dev_respond(d, q, OHACP_ST_OK, NULL, 0);
    drop_slot(d, slot, OHACP_RECREASON_CLIENT);
    ohacp_dev_tws_changed(d, 1u << OHACP_DEV_TWS_BINDINGS);
}

#if OHACP_CFG_TWS
void ohacp_dev_binding_rec(const ohacp_dev_t *d, uint8_t slot, uint8_t rec[OHACP_BINDING_REC_LEN])
{
    memset(rec, 0, OHACP_BINDING_REC_LEN);
    if (d->bindings[slot].used) {
        rec_encode(&d->bindings[slot], rec);
    }
}

int ohacp_dev_bindings_sync(ohacp_dev_t *d, const uint8_t *recs)
{
    uint8_t rec[OHACP_BINDING_REC_LEN], i;
    ohacp_dev_binding_t b;
    int rc = 0;
    for (i = 0; i < OHACP_CFG_BIND_SLOTS; i++, recs += OHACP_BINDING_REC_LEN) {
        ohacp_dev_binding_rec(d, i, rec);
        if (memcmp(rec, recs, sizeof rec) == 0) {
            continue;
        }
        if (d->bindings[i].used) { /* its sessions and recordings end with it (spec 6.9) */
            if (erase_key(d, i) != 0) {
                rc = -1;
                continue;
            }
            drop_slot(d, i, OHACP_RECREASON_DEVICE_LOCAL);
        }
        rec_decode(recs, i, &b);
        if (b.used) {
            if (d->port.binding_store(d->port.user, i, recs) != 0) {
                rc = -1;
            } else {
                d->bindings[i] = b;
            }
        }
    }
    memset(rec, 0, sizeof rec);
    memset(&b, 0, sizeof b);
    return rc;
}
#endif

int ohacp_dev_factory_reset(ohacp_dev_t *d)
{
    uint8_t i;
    int rc = 0;
    ohacp_dev_bind_cancel(d);
    for (i = 0; i < OHACP_CFG_BIND_SLOTS; i++) {
        if (erase_key(d, i) != 0) {
            rc = -1;
        }
        drop_slot(d, i, OHACP_RECREASON_DEVICE_LOCAL);
    }
    ohacp_dev_policy_clear(d); /* nobody is left who chose it */
    ohacp_dev_noise_clear(d);  /* factory settings (spec 3.10) */
    ohacp_dev_notice_clear(d); /* notice off, app's notice audio dropped (spec 5.11) */
    ohacp_dev_tws_changed(d, 0x0Fu); /* everything, also on the other earbud */
    return rc;
}
