/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Device core: lifecycle, link events, request reassembly (spec 2.4), timers. */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_proto_version.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"
#include "ohacp/ohacp_tlv.h"

#if OHACP_CFG_RX_MSG_MAX < 64 || OHACP_CFG_RX_SLOTS < 2 || OHACP_CFG_MAX_SESSIONS < 1 || \
    OHACP_CFG_BIND_SLOTS < 1 || OHACP_CFG_MAX_OUTSTANDING < 1 || OHACP_CFG_CTL_TXQ_BYTES < 128
#error "ohacp_config.h: value below the minimum required by the specification"
#endif

uint32_t ohacp_dev_now(const ohacp_dev_t *d)
{
    return d->port.now_ms(d->port.user);
}

uint64_t ohacp_dev_now_us(const ohacp_dev_t *d)
{
    return d->port.now_us != NULL ? d->port.now_us(d->port.user)
                                  : (uint64_t)ohacp_dev_now(d) * 1000u;
}

void ohacp_dev_lock(ohacp_dev_t *d)
{
    if (d->port.lock != NULL) {
        d->port.lock(d->port.user);
    }
}

void ohacp_dev_unlock(ohacp_dev_t *d)
{
    if (d->port.unlock != NULL) {
        d->port.unlock(d->port.user);
    }
}

int ohacp_dev_init(ohacp_dev_t *d, const ohacp_dev_cfg_t *cfg, const ohacp_dev_port_t *port)
{
    uint8_t i;
    memset(d, 0, sizeof *d);
    d->cfg = *cfg;
    d->port = *port;
    for (i = 0; i < OHACP_CFG_RX_SLOTS; i++) {
        d->rx_slots[i].buf = d->rx_buf[i];
        d->rx_slots[i].cap = OHACP_CFG_RX_MSG_MAX;
    }
    ohacp_reasm_init(&d->reasm, OHACP_REASM_FROM_CLIENT, d->rx_slots, OHACP_CFG_RX_SLOTS);
    ohacp_dev_bindings_load(d);
    ohacp_dev_rec_init(d);
    ohacp_dev_rec_id_load(d);
    ohacp_dev_archive_mount(d);
    ohacp_dev_policy_load(d);
    ohacp_dev_noise_load(d);
    ohacp_dev_notice_load(d);
    ohacp_dev_tws_load(d);
    return OHACP_OK;
}

void ohacp_dev_info(const ohacp_dev_t *d, uint8_t out[OHACP_INFO_LEN])
{
    ohacp_info_t info;
    ohacp_wr_t w;
    memset(&info, 0, sizeof info);
    info.proto_major = OHACP_PROTOCOL_VERSION_MAJOR;
    info.proto_minor = OHACP_PROTOCOL_VERSION_MINOR;
    info.flags = OHACP_CFG_DEV_MODE ? OHACP_INFO_FLAG_DEV_MODE : 0u;
    info.component = d->cfg.component;
    info.rx_max_msg = OHACP_CFG_RX_MSG_MAX;
    memcpy(info.device_id, d->cfg.device_id, sizeof info.device_id);
    ohacp_wr_init(&w, out, OHACP_INFO_LEN);
    ohacp_info_write(&w, &info);
}

void ohacp_dev_connected(ohacp_dev_t *d, uint16_t att_mtu)
{
    ohacp_dev_disconnected(d);
    if (ohacp_dev_is_secondary(d)) {
        return; /* only the primary serves clients (spec 2.2) */
    }
    d->connected = 1;
    d->att_mtu = att_mtu < 23u ? 23u : att_mtu;
}

void ohacp_dev_mtu_changed(ohacp_dev_t *d, uint16_t att_mtu)
{
    if (att_mtu >= 23u) {
        d->att_mtu = att_mtu;
    }
}

void ohacp_dev_disconnected(ohacp_dev_t *d)
{
    d->connected = 0;
    ohacp_reasm_reset(&d->reasm);
    ohacp_dev_txq_reset(d);
    ohacp_dev_sessions_drop(d);
    ohacp_dev_fetch_reset(d);
    ohacp_dev_bind_cancel(d);
    d->chal_valid = 0;
}

int ohacp_dev_check_body(ohacp_dev_t *d, const ohacp_req_t *q, size_t fixed_len,
                         const uint8_t *known, size_t nknown)
{
    uint8_t bad = 0;
    int rc;
    if (q->body_len < fixed_len) {
        ohacp_dev_respond(d, q, OHACP_ST_INVALID_PARAM, NULL, 0);
        return 0;
    }
    rc = ohacp_tlv_scan(q->body + fixed_len, q->body_len - fixed_len, known, nknown, &bad);
    if (rc == OHACP_E_UNSUPPORTED) {
        ohacp_dev_respond(d, q, OHACP_ST_UNSUPPORTED, &bad, 1);
        return 0;
    }
    if (rc != OHACP_OK) {
        ohacp_dev_respond(d, q, OHACP_ST_INVALID_PARAM, NULL, 0);
        return 0;
    }
    return 1;
}

void ohacp_dev_on_rx(ohacp_dev_t *d, const uint8_t *pkt, size_t len)
{
    ohacp_msg_view_t m;
    if (!d->connected) {
        return;
    }
    if (ohacp_reasm_push(&d->reasm, pkt, len, &m) == OHACP_REASM_COMPLETE &&
        m.ch == OHACP_CH_CONTROL) {
        ohacp_dev_request(d, m.data, m.len);
    }
}

void ohacp_dev_poll(ohacp_dev_t *d)
{
    uint32_t now = ohacp_dev_now(d);
    ohacp_dev_bind_poll(d, now);
    ohacp_dev_auth_poll(d, now);
    ohacp_dev_rec_poll(d, now);
    ohacp_dev_measure_poll(d, now);
    ohacp_dev_archive_poll(d);
    ohacp_dev_noise_poll(d);
    ohacp_dev_notice_poll(d);
    ohacp_dev_tws_poll(d, now);
    ohacp_dev_settings_poll(d);
}

void ohacp_dev_set_call_state(ohacp_dev_t *d, uint8_t state, uint8_t route, uint8_t sco_codec)
{
    uint8_t body[3];
    ohacp_wr_t w;
    ohacp_call_state_t old = d->call;
    if (d->call.state == state && d->call.route == route && d->call.sco_codec == sco_codec) {
        return;
    }
    if (state != OHACP_CALL_IDLE) { /* before the call begins: it is not a recording of this call */
        ohacp_dev_measure_stop(d, OHACP_SEGEND_CAPTURE_LOST, OHACP_RECREASON_CALL_START, NULL);
    }
    d->call.state = state;
    d->call.route = route;
    d->call.sco_codec = sco_codec;
    ohacp_wr_init(&w, body, sizeof body);
    ohacp_call_state_write(&w, &d->call);
    ohacp_dev_event(d, OHACP_EV_CALL_STATE, 0, body, sizeof body);
    ohacp_dev_noise_call(d, state);
    ohacp_dev_notice_call(d, state);
    ohacp_dev_rec_id_call(d);
    ohacp_dev_number_poll(d); /* before the recording may end with the call */
    ohacp_dev_rec_call_changed(d, &old);
    ohacp_dev_number_call(d);
}
