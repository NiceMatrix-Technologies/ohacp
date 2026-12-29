/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Requests of the clients: rate limit, sessions, and the handler of every opcode (spec 3.1-3.3, 3.9). */
#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

/* Spec 3.9: at most OHACP_DEV_UNAUTH_PER_S unauthenticated requests per second. */
static int unauth_allowed(ohacp_dev_t *d)
{
    uint32_t now = ohacp_dev_now(d);
    if ((uint32_t)(now - d->unauth_window_ms) >= 1000u) {
        d->unauth_window_ms = now;
        d->unauth_count = 0;
    }
    return d->unauth_count++ < OHACP_DEV_UNAUTH_PER_S;
}

/* Opcodes of the specification, whether or not this build supports them; production firmware does not
 * know those of ANC debugging (spec 3.13). VENDOR is not one: a device
 * that does not know the company identifier answers UNKNOWN_OPCODE (spec 3.8). */
static int is_known_opcode(uint8_t op)
{
    return (op >= OHACP_OP_HELLO && op <= OHACP_OP_GET_STATUS) ||
           op == OHACP_OP_GET_NOISE_CONTROL || op == OHACP_OP_SET_NOISE_CONTROL ||
           (OHACP_CFG_ANC_DEBUG && (op == OHACP_OP_ANC_MEASURE || op == OHACP_OP_ANC_LOAD)) ||
           (op >= OHACP_OP_GET_RECORDING_NOTICE && op <= OHACP_OP_WRITE_NOTICE_AUDIO) ||
           (op >= OHACP_OP_GET_SETTINGS && op <= OHACP_OP_DEVICE_ACTION) ||
           (op >= OHACP_OP_BIND_REQUEST && op <= OHACP_OP_GRANT_ACCESS) ||
           (op >= OHACP_OP_START_RECORDING && op <= OHACP_OP_TIME_SYNC) ||
           (op >= OHACP_OP_ACK_COMMIT && op <= OHACP_OP_DELETE_RECORDING) ||
           op == OHACP_OP_ACQUIRE_CONTROL || op == OHACP_OP_RELEASE_CONTROL;
}

static void dispatch_unauth(ohacp_dev_t *d, const ohacp_req_t *q)
{
    if (!unauth_allowed(d)) {
        ohacp_dev_respond(d, q, OHACP_ST_BUSY, NULL, 0);
        return;
    }
    switch (q->opcode) {
    case OHACP_OP_HELLO: ohacp_dev_hello(d, q); break;
    case OHACP_OP_GET_CAPABILITIES: ohacp_dev_get_caps(d, q); break;
    case OHACP_OP_BIND_REQUEST: ohacp_dev_bind_request(d, q); break;
    case OHACP_OP_AUTH_CHALLENGE: ohacp_dev_auth_challenge(d, q); break;
    case OHACP_OP_AUTH_PROVE: ohacp_dev_auth_prove(d, q); break;
    default:
        ohacp_dev_respond(d, q, is_known_opcode(q->opcode) ? OHACP_ST_NOT_AUTHENTICATED
                                                          : OHACP_ST_UNKNOWN_OPCODE, NULL, 0);
        break;
    }
}

static void dispatch_session(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s)
{
    switch (q->opcode) {
    case OHACP_OP_HELLO: ohacp_dev_hello(d, q); break;
    case OHACP_OP_GET_CAPABILITIES: ohacp_dev_get_caps(d, q); break;
    case OHACP_OP_GET_STATUS: ohacp_dev_get_status(d, q, s); break;
    case OHACP_OP_UNBIND: ohacp_dev_unbind(d, q, s); break;
    case OHACP_OP_END_SESSION:
        if (ohacp_dev_check_body(d, q, 0, NULL, 0)) {
            ohacp_dev_respond(d, q, OHACP_ST_OK, NULL, 0);
            ohacp_dev_session_end(d, s, OHACP_SESSEND_CLIENT);
        }
        break;
    case OHACP_OP_START_RECORDING: ohacp_dev_start_recording(d, q, s); break;
    case OHACP_OP_STOP_RECORDING: ohacp_dev_stop_recording(d, q, s); break;
#if OHACP_CFG_RATE_ADAPT /* otherwise UNSUPPORTED (default) */
    case OHACP_OP_SET_STREAM_CONFIG: ohacp_dev_set_stream_config(d, q, s); break;
#endif
    case OHACP_OP_TIME_SYNC: ohacp_dev_time_sync(d, q); break;
#if OHACP_CFG_SETTINGS
    case OHACP_OP_GET_SETTINGS: ohacp_dev_get_settings(d, q); break;
    case OHACP_OP_SET_SETTING: ohacp_dev_set_setting(d, q, s); break;
    case OHACP_OP_DEVICE_ACTION: ohacp_dev_action(d, q, s); break;
#endif
    case OHACP_OP_ACQUIRE_CONTROL: ohacp_dev_acquire_control(d, q, s); break;
    case OHACP_OP_RELEASE_CONTROL: ohacp_dev_release_control(d, q, s); break;
#if OHACP_CFG_NOISE_CONTROL /* otherwise UNSUPPORTED (default) */
    case OHACP_OP_GET_NOISE_CONTROL: ohacp_dev_get_noise(d, q); break;
    case OHACP_OP_SET_NOISE_CONTROL: ohacp_dev_set_noise(d, q); break;
#endif
#if OHACP_DEV_ANC_MEASURE
    case OHACP_OP_ANC_MEASURE: ohacp_dev_anc_measure(d, q, s); break;
#endif
#if OHACP_CFG_ANC_DEBUG
    case OHACP_OP_ANC_LOAD: ohacp_dev_anc_load(d, q, s); break;
#endif
#if OHACP_CFG_RECORDING_NOTICE /* otherwise UNSUPPORTED (default) */
    case OHACP_OP_GET_RECORDING_NOTICE: ohacp_dev_get_notice(d, q); break;
    case OHACP_OP_SET_RECORDING_NOTICE: ohacp_dev_set_notice(d, q, s); break;
    case OHACP_OP_WRITE_NOTICE_AUDIO: ohacp_dev_write_notice(d, q, s); break;
#endif
#if OHACP_DEV_AUTO /* otherwise UNSUPPORTED (default) */
    case OHACP_OP_SET_CAPTURE_POLICY: ohacp_dev_set_capture_policy(d, q, s); break;
#endif
#if OHACP_DEV_SPOOL /* without a retention store these answer UNSUPPORTED (default) */
    case OHACP_OP_ACK_COMMIT: ohacp_dev_ack_commit(d, q, s); break;
    case OHACP_OP_LIST_RECORDINGS: ohacp_dev_list_recordings(d, q, s); break;
    case OHACP_OP_GET_RECORDING_INFO: ohacp_dev_recording_info(d, q, s); break;
    case OHACP_OP_FETCH: ohacp_dev_fetch(d, q, s); break;
    case OHACP_OP_FETCH_CANCEL: ohacp_dev_fetch_cancel(d, q, s); break;
    case OHACP_OP_DELETE_RECORDING: ohacp_dev_delete_recording(d, q, s); break;
    case OHACP_OP_GRANT_ACCESS: ohacp_dev_grant_access(d, q, s); break;
#endif
    default:
        ohacp_dev_respond(d, q, is_known_opcode(q->opcode) ? OHACP_ST_UNSUPPORTED
                                                          : OHACP_ST_UNKNOWN_OPCODE, NULL, 0);
        break;
    }
}

void ohacp_dev_request(ohacp_dev_t *d, const uint8_t *msg, size_t len)
{
    ohacp_req_t q;
    ohacp_dev_session_t *s;
    if (ohacp_req_parse(msg, len, &q) != OHACP_OK) {
        if (len >= OHACP_REQ_HDR_LEN && msg[1] == 0u) { /* a header we can answer */
            q.opcode = msg[0];
            q.session = 0;
            q.seq = ohacp_get_u16(msg + 2);
            ohacp_dev_respond(d, &q, OHACP_ST_INVALID_PARAM, NULL, 0);
        }
        return;
    }
    if (q.session == 0u) {
        dispatch_unauth(d, &q);
        return;
    }
    s = ohacp_dev_auth_request(d, &q, msg, len);
    if (s != NULL) {
        dispatch_session(d, &q, s);
    }
}
