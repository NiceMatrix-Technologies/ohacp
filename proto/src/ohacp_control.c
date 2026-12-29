/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp/ohacp_control.h"

#include "ohacp/ohacp_result.h"

int ohacp_req_parse(const uint8_t *msg, size_t len, ohacp_req_t *out)
{
    size_t body_end;
    if (len < OHACP_REQ_HDR_LEN || msg[0] == 0u || msg[0] >= OHACP_EVENT_MIN) {
        return OHACP_E_MALFORMED;
    }
    out->opcode = msg[0];
    out->session = msg[1];
    out->seq = ohacp_get_u16(msg + 2);
    body_end = len;
    out->tag = NULL;
    if (out->session != 0u) {
        if (len < OHACP_REQ_HDR_LEN + OHACP_REQ_TAG_LEN) {
            return OHACP_E_MALFORMED;
        }
        body_end = len - OHACP_REQ_TAG_LEN;
        out->tag = msg + body_end;
    }
    out->body = msg + OHACP_REQ_HDR_LEN;
    out->body_len = body_end - OHACP_REQ_HDR_LEN;
    return OHACP_OK;
}

int ohacp_rsp_parse(const uint8_t *msg, size_t len, ohacp_rsp_t *out)
{
    if (len < OHACP_RSP_HDR_LEN || msg[0] == 0u || msg[0] >= OHACP_EVENT_MIN) {
        return OHACP_E_MALFORMED;
    }
    out->opcode = msg[0];
    out->session = msg[1];
    out->seq = ohacp_get_u16(msg + 2);
    out->status = msg[4];
    out->body = msg + OHACP_RSP_HDR_LEN;
    out->body_len = len - OHACP_RSP_HDR_LEN;
    return OHACP_OK;
}

int ohacp_evt_parse(const uint8_t *msg, size_t len, ohacp_evt_t *out)
{
    if (len < OHACP_EVT_HDR_LEN || msg[0] < OHACP_EVENT_MIN || msg[0] == 0xFFu) {
        return OHACP_E_MALFORMED;
    }
    out->code = msg[0];
    out->session = msg[1];
    out->body = msg + OHACP_EVT_HDR_LEN;
    out->body_len = len - OHACP_EVT_HDR_LEN;
    return OHACP_OK;
}

int ohacp_ctl_is_event(const uint8_t *msg, size_t len)
{
    return len > 0u && msg[0] >= OHACP_EVENT_MIN;
}

void ohacp_req_write_hdr(ohacp_wr_t *w, uint8_t opcode, uint8_t session, uint16_t seq)
{
    ohacp_wr_u8(w, opcode);
    ohacp_wr_u8(w, session);
    ohacp_wr_u16(w, seq);
}

void ohacp_rsp_write_hdr(ohacp_wr_t *w, uint8_t opcode, uint8_t session, uint16_t seq,
                         uint8_t status)
{
    ohacp_req_write_hdr(w, opcode, session, seq);
    ohacp_wr_u8(w, status);
}

void ohacp_evt_write_hdr(ohacp_wr_t *w, uint8_t code, uint8_t session)
{
    ohacp_wr_u8(w, code);
    ohacp_wr_u8(w, session);
}
