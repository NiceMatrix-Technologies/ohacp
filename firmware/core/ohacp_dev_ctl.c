/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* HELLO, GET_CAPABILITIES and GET_STATUS (spec 3.4-3.6). */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_proto_version.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"
#include "ohacp/ohacp_tlv.h"

void ohacp_dev_hello(ohacp_dev_t *d, const ohacp_req_t *q)
{
    static const uint8_t known[] = {OHACP_TLV_CLIENT_NAME};
    ohacp_hello_req_t in;
    ohacp_hello_rsp_t out;
    uint8_t body[OHACP_HELLO_RSP_LEN];
    ohacp_wr_t w;
    if (!ohacp_dev_check_body(d, q, OHACP_HELLO_REQ_LEN, known, sizeof known)) {
        return;
    }
    if (ohacp_hello_req_read(q->body, q->body_len, &in) != OHACP_OK ||
        in.min_major > in.max_major || in.client_rx_max < OHACP_CLIENT_RX_MIN) {
        ohacp_dev_respond(d, q, OHACP_ST_INVALID_PARAM, NULL, 0);
        return;
    }
    if (in.min_major > OHACP_PROTOCOL_VERSION_MAJOR || in.max_major < OHACP_PROTOCOL_VERSION_MAJOR) {
        body[0] = OHACP_PROTOCOL_VERSION_MAJOR; /* supported [min_major, max_major] */
        body[1] = OHACP_PROTOCOL_VERSION_MAJOR;
        ohacp_dev_respond(d, q, OHACP_ST_UNSUPPORTED_VERSION, body, 2);
        return;
    }
    memset(&out, 0, sizeof out);
    out.major = OHACP_PROTOCOL_VERSION_MAJOR;
    out.minor = OHACP_PROTOCOL_VERSION_MINOR;
    if (in.max_major == OHACP_PROTOCOL_VERSION_MAJOR && in.max_minor < out.minor) {
        out.minor = in.max_minor;
    }
    out.dev_rx_max = OHACP_CFG_RX_MSG_MAX;
    out.dev_tx_max = OHACP_DEV_TX_MAX;
    out.max_outstanding = OHACP_CFG_MAX_OUTSTANDING;
    out.max_sessions = OHACP_CFG_MAX_SESSIONS;
    out.features = d->cfg.features;
    if (!ohacp_dev_archive_ready(d)) {
        out.features &= ~(uint32_t)OHACP_FEAT_OFFLINE; /* no usable flash area */
    }
    if (!ohacp_dev_auto_available(d)) {
        out.features &= ~(uint32_t)OHACP_FEAT_AUTO_CAPTURE; /* no setting storage */
    }
    /* Never announce what this build does not contain (ADR-0012), whatever cfg.features says. */
    if (!OHACP_DEV_SPOOL) {
        out.features &= ~(uint32_t)(OHACP_FEAT_SPOOL | OHACP_FEAT_SPOOL_VOLATILE);
    }
    if (OHACP_CFG_MAX_SESSIONS < 2) {
        out.features &= ~(uint32_t)OHACP_FEAT_MULTI_SESSION;
    }
    if (!OHACP_CFG_CAPTURE_TIMESTAMPS) {
        out.features &= ~(uint32_t)OHACP_FEAT_TIME_ANCHOR;
    }
    if (!ohacp_dev_noise_available(d)) {
        out.features &= ~(uint32_t)OHACP_FEAT_NOISE_CONTROL;
    }
#if OHACP_CFG_ANC_DEBUG
    if (!ohacp_dev_debug_available(d))
#endif
    {
        out.features &= ~(uint32_t)OHACP_FEAT_ANC_DEBUG;
    }
    if (!ohacp_dev_notice_available(d)) {
        out.features &= ~(uint32_t)OHACP_FEAT_RECORDING_NOTICE;
    }
    if (!ohacp_dev_settings_available(d)) {
        out.features &= ~(uint32_t)OHACP_FEAT_SETTINGS;
    }
    if (!OHACP_CFG_SETTINGS) {
        out.features &= ~(uint32_t)OHACP_FEAT_DEVICE_STATE;
    }
    if (!OHACP_CFG_CALL_NUMBER) {
        out.features &= ~(uint32_t)OHACP_FEAT_CALL_NUMBER;
    }
    ohacp_wr_init(&w, body, sizeof body);
    ohacp_hello_rsp_write(&w, &out);
    ohacp_dev_respond(d, q, OHACP_ST_OK, body, w.pos);
}

void ohacp_dev_get_caps(ohacp_dev_t *d, const ohacp_req_t *q)
{
    ohacp_wr_t w;
    if (!ohacp_dev_check_body(d, q, 1, NULL, 0)) {
        return;
    }
    if (q->body[0] != 0u) { /* everything fits in page 0 */
        ohacp_dev_respond(d, q, OHACP_ST_INVALID_PARAM, NULL, 0);
        return;
    }
    if (!ohacp_dev_ctl_begin(d, &w)) {
        return;
    }
    ohacp_rsp_write_hdr(&w, q->opcode, q->session, q->seq, OHACP_ST_OK);
#if OHACP_CFG_CAPS_PAGE
    ohacp_wr_bytes(&w, d->cfg.caps_page, d->cfg.caps_page_len); /* tools/caps-page */
#else
    ohacp_caps_write_page(&w, 0, 0, d->cfg.caps);
#if OHACP_CFG_SETTINGS
    ohacp_caps_write_settings(&w, d->cfg.caps);
#endif
#endif
    ohacp_dev_ctl_commit(d, &w);
}

void ohacp_dev_get_status(ohacp_dev_t *d, const ohacp_req_t *q, const ohacp_dev_session_t *s)
{
    uint8_t v[8], battery;
    ohacp_wr_t w, vw;
    ohacp_recording_state_t rs;
    ohacp_buffer_state_t bs;
    int audience = ohacp_dev_rec_audience(d);
    if (!ohacp_dev_check_body(d, q, 0, NULL, 0) || !ohacp_dev_ctl_begin(d, &w)) {
        return;
    }
    ohacp_rsp_write_hdr(&w, q->opcode, q->session, q->seq, OHACP_ST_OK);
    ohacp_wr_init(&vw, v, sizeof v);
    ohacp_call_state_write(&vw, &d->call);
    ohacp_tlv_put(&w, OHACP_TLV_CALL_STATE, 0, v, (uint8_t)vw.pos);
    if (d->rec.state != OHACP_RECSTATE_STOPPED && (audience == 0 || audience == s->id)) { /* spec 3.6, 3.13 */
        rs.recording_id = d->rec.id;
        rs.state = d->rec.state;
        rs.retention = d->rec.retention;
        rs.reason = OHACP_RECREASON_CLIENT;
        ohacp_wr_init(&vw, v, sizeof v);
        ohacp_recording_state_write(&vw, &rs);
        ohacp_tlv_put(&w, OHACP_TLV_RECORDING_STATE, 0, v, (uint8_t)vw.pos);
    }
    ohacp_dev_lock(d);
    bs.level = (uint8_t)((uint32_t)d->rec.ring.used * 100u / d->rec.ring.cap);
    bs.pending_bytes = d->rec.ring.used;
    ohacp_dev_unlock(d);
    bs.flags = (uint8_t)(bs.level >= 75u ? 1u : 0u);
    ohacp_wr_init(&vw, v, sizeof v);
    ohacp_buffer_state_write(&vw, &bs);
    ohacp_tlv_put(&w, OHACP_TLV_BUFFER_STATE, 0, v, (uint8_t)vw.pos);
    battery = d->port.battery_pct != NULL ? d->port.battery_pct(d->port.user) : 0xFFu;
    ohacp_tlv_put(&w, OHACP_TLV_BATTERY, 0, &battery, 1);
    v[0] = d->rec.controller;
    ohacp_tlv_put(&w, OHACP_TLV_CONTROLLER, 0, v, 1);
    ohacp_dev_state_tlv(d, &w);
    ohacp_dev_policy_tlv(d, &w);
#if OHACP_DEV_ARCHIVE
    if (d->rec.arc_ready) {
        ohacp_put_u32(v, ohacp_archive_free_bytes(&d->rec.arc));
        ohacp_tlv_put(&w, OHACP_TLV_STORAGE_FREE, 0, v, 4);
#if OHACP_CFG_TWS
        ohacp_put_u32(v, ohacp_dev_archive_lost(d) + d->tws.peer_lost); /* both earbuds */
#else
        ohacp_put_u32(v, ohacp_dev_archive_lost(d));
#endif
        ohacp_tlv_put(&w, OHACP_TLV_STORAGE_LOST, 0, v, 4);
    }
#endif
    ohacp_dev_ctl_commit(d, &w);
}
