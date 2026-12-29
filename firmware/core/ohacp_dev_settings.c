/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Device settings, state and actions (spec 3.11, 3.12, ADR-0019). The platform owns the values; this
 * module checks requests against the declared capabilities, permissions and the call, tells every
 * client about changes, and keeps both earbuds the same (ohacp_dev_tws_sync.c).
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"
#include "ohacp/ohacp_tlv.h"

#if OHACP_CFG_SETTINGS

int ohacp_dev_settings_available(const ohacp_dev_t *d)
{
    return d->cfg.caps != NULL && d->cfg.caps->settings_len > 0u && d->port.dev_setting_get != NULL &&
           d->port.dev_setting_set != NULL;
}

static int offered(const ohacp_dev_t *d, uint8_t id, ohacp_setting_t *cap)
{
    return ohacp_dev_settings_available(d) &&
           ohacp_setting_find(d->cfg.caps->settings, d->cfg.caps->settings_len, id, cap);
}

/* Appends the current value of a setting; 0 if it cannot be read. */
static int put(ohacp_dev_t *d, uint8_t id, ohacp_wr_t *w)
{
    uint8_t val[OHACP_SETTING_VALUE_MAX];
    int n = d->port.dev_setting_get(d->port.user, id, val, (uint8_t)sizeof val);
    if (n < 0 || n > (int)sizeof val) {
        return 0;
    }
    ohacp_setting_write(w, id, val, (uint8_t)n);
    return 1;
}

void ohacp_dev_get_settings(ohacp_dev_t *d, const ohacp_req_t *q)
{
    ohacp_setting_iter_t it;
    ohacp_setting_t cap;
    ohacp_wr_t w;
    if (!ohacp_dev_settings_available(d)) {
        ohacp_dev_respond(d, q, OHACP_ST_UNSUPPORTED, NULL, 0);
        return;
    }
    if (!ohacp_dev_ctl_begin(d, &w)) {
        return;
    }
    ohacp_rsp_write_hdr(&w, q->opcode, q->session, q->seq, OHACP_ST_OK);
    ohacp_setting_iter_init(&it, d->cfg.caps->settings, d->cfg.caps->settings_len);
    while (ohacp_setting_next(&it, &cap) == 1) { /* asked for: these ids; an empty request: all */
        if (q->body_len == 0u || memchr(q->body, cap.id, q->body_len) != NULL) {
            (void)put(d, cap.id, &w);
        }
    }
    ohacp_dev_ctl_commit(d, &w);
}

static void tell(ohacp_dev_t *d, uint8_t id)
{
    uint8_t body[2u + OHACP_SETTING_VALUE_MAX];
    ohacp_wr_t w;
    ohacp_wr_init(&w, body, sizeof body);
    if (put(d, id, &w)) {
        ohacp_dev_event(d, OHACP_EV_SETTING_CHANGED, 0, body, w.pos);
    }
}

void ohacp_dev_set_setting(ohacp_dev_t *d, const ohacp_req_t *q, const ohacp_dev_session_t *s)
{
    ohacp_setting_iter_t it;
    ohacp_setting_t val, cap;
    uint8_t st = OHACP_ST_OK, body[2u + OHACP_SETTING_VALUE_MAX];
    ohacp_wr_t w;
    ohacp_wr_init(&w, body, sizeof body);
    ohacp_setting_iter_init(&it, q->body, q->body_len);
    if (!ohacp_dev_settings_available(d)) {
        st = OHACP_ST_UNSUPPORTED;
    } else if ((s->permissions & OHACP_PERM_CONFIGURE) == 0u) {
        st = OHACP_ST_NOT_PERMITTED;
    } else if (ohacp_setting_next(&it, &val) != 1) {
        st = OHACP_ST_INVALID_PARAM;
    } else if (!offered(d, val.id, &cap)) {
        st = OHACP_ST_UNSUPPORTED;
    } else if (!ohacp_setting_valid(&cap, &val)) {
        st = OHACP_ST_INVALID_PARAM;
    } else if (ohacp_setting_link(val.id) && d->call.state != OHACP_CALL_IDLE) {
        st = OHACP_ST_BAD_STATE;
    } else if (d->port.dev_setting_set(d->port.user, val.id, val.val, val.len) != 0 || !put(d, val.id, &w)) {
        st = OHACP_ST_INTERNAL_ERROR;
    }
    ohacp_dev_respond(d, q, st, body, st == OHACP_ST_OK ? w.pos : 0u);
    if (st == OHACP_ST_OK) {
        ohacp_dev_setting_changed(d, val.id);
    }
}

void ohacp_dev_setting_changed(ohacp_dev_t *d, uint8_t id)
{
    ohacp_setting_t cap;
    if (offered(d, id, &cap)) {
        tell(d, id);
        ohacp_dev_tws_changed(d, 1u << OHACP_DEV_TWS_SETTINGS);
    }
}

void ohacp_dev_settings_write(ohacp_dev_t *d, ohacp_wr_t *w)
{
    ohacp_setting_iter_t it;
    ohacp_setting_t cap;
    if (!ohacp_dev_settings_available(d)) {
        return;
    }
    ohacp_setting_iter_init(&it, d->cfg.caps->settings, d->cfg.caps->settings_len);
    while (ohacp_setting_next(&it, &cap) == 1) {
        (void)put(d, cap.id, w);
    }
}

/* The settings of the other earbud: what differs is set here as well. */
int ohacp_dev_settings_sync(ohacp_dev_t *d, const uint8_t *p, size_t len)
{
    ohacp_setting_iter_t it;
    ohacp_setting_t val, cap;
    int rc = 0;
    ohacp_setting_iter_init(&it, p, len);
    while (ohacp_setting_next(&it, &val) == 1) {
        uint8_t now[OHACP_SETTING_VALUE_MAX];
        int n;
        if (!offered(d, val.id, &cap) || !ohacp_setting_valid(&cap, &val)) {
            continue; /* not on this earbud */
        }
        n = d->port.dev_setting_get(d->port.user, val.id, now, (uint8_t)sizeof now);
        if (n == (int)val.len && memcmp(now, val.val, val.len) == 0) {
            continue;
        }
        if (d->port.dev_setting_set(d->port.user, val.id, val.val, val.len) != 0) {
            rc = -1;
        } else {
            tell(d, val.id);
        }
    }
    return rc;
}

/* ---- state and actions ---- */

static void state_body(const ohacp_dev_t *d, uint8_t body[OHACP_DEVICE_STATE_LEN])
{
    ohacp_wr_t w;
    ohacp_wr_init(&w, body, OHACP_DEVICE_STATE_LEN);
    ohacp_device_state_write(&w, &d->state);
}

void ohacp_dev_set_state(ohacp_dev_t *d, const ohacp_device_state_t *state)
{
    uint8_t body[OHACP_DEVICE_STATE_LEN];
    if (d->state_known && memcmp(&d->state, state, sizeof *state) == 0) {
        return;
    }
    d->state = *state;
    d->state_known = 1;
    state_body(d, body);
    ohacp_dev_event(d, OHACP_EV_DEVICE_STATE, 0, body, sizeof body);
}

void ohacp_dev_state_tlv(const ohacp_dev_t *d, ohacp_wr_t *w)
{
    uint8_t body[OHACP_DEVICE_STATE_LEN];
    if (d->state_known) {
        state_body(d, body);
        ohacp_tlv_put(w, OHACP_TLV_DEVICE_STATE, 0, body, sizeof body);
    }
}

static uint8_t find(ohacp_dev_t *d, uint8_t parts)
{
    uint8_t i;
    if ((parts & ~d->cfg.caps->find_parts) != 0u) {
        return OHACP_ST_UNSUPPORTED;
    }
    if (parts != 0u && d->call.state != OHACP_CALL_IDLE) {
        return OHACP_ST_BAD_STATE;
    }
    for (i = 0; i < 2u; i++) { /* loud, so never in an ear */
        if ((parts & (1u << i)) != 0u && d->state_known && (d->state.part[i].state & OHACP_PARTSTATE_WORN) != 0u) {
            return OHACP_ST_BAD_STATE;
        }
    }
    return d->port.dev_action(d->port.user, OHACP_ACTION_FIND, parts) == 0 ? OHACP_ST_OK : OHACP_ST_INTERNAL_ERROR;
}

void ohacp_dev_action(ohacp_dev_t *d, const ohacp_req_t *q, const ohacp_dev_session_t *s)
{
    uint8_t st, action;
    if (!ohacp_dev_check_body(d, q, 2, NULL, 0)) {
        return;
    }
    action = q->body[0];
    if (d->cfg.caps == NULL || d->port.dev_action == NULL || action == 0u || action > 8u ||
        ((d->cfg.caps->actions >> (action - 1u)) & 1u) == 0u) {
        st = OHACP_ST_UNSUPPORTED;
    } else if ((s->permissions & (action == OHACP_ACTION_FACTORY_RESET ? OHACP_PERM_ADMIN : OHACP_PERM_CONFIGURE)) == 0u) {
        st = OHACP_ST_NOT_PERMITTED;
    } else if (action == OHACP_ACTION_FIND) {
        st = find(d, q->body[1]);
    } else if (action == OHACP_ACTION_FACTORY_RESET) {
        st = d->call.state != OHACP_CALL_IDLE ? OHACP_ST_BAD_STATE : OHACP_ST_OK;
        d->reset_due = (uint8_t)(st == OHACP_ST_OK);
    } else {
        st = OHACP_ST_UNSUPPORTED;
    }
    ohacp_dev_respond(d, q, st, NULL, 0);
}

/* The reset runs once the answer has left the device (or the link is gone). */
void ohacp_dev_settings_poll(ohacp_dev_t *d)
{
    if (d->reset_due && (!d->connected || (d->ctlq_len == 0u && !d->frag_active))) {
        d->reset_due = 0;
        (void)ohacp_dev_factory_reset(d);
        (void)d->port.dev_action(d->port.user, OHACP_ACTION_FACTORY_RESET, 0);
        ohacp_dev_tws_changed(d, 1u << OHACP_DEV_TWS_SETTINGS); /* the other earbud: these values, too */
    }
}

#else

void ohacp_dev_setting_changed(ohacp_dev_t *d, uint8_t id)
{
    (void)d;
    (void)id;
}

void ohacp_dev_set_state(ohacp_dev_t *d, const ohacp_device_state_t *state)
{
    (void)d;
    (void)state;
}

#endif /* OHACP_CFG_SETTINGS */
