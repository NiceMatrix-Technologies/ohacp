/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp/ohacp_msg_session.h"

#include <string.h>

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"
#include "ohacp/ohacp_tlv.h"

int ohacp_info_read(const uint8_t *p, size_t len, ohacp_info_t *out)
{
    if (len < OHACP_INFO_LEN) {
        return OHACP_E_MALFORMED;
    }
    out->proto_major = p[0];
    out->proto_minor = p[1];
    out->flags = p[2];
    out->component = p[3];
    out->rx_max_msg = ohacp_get_u16(p + 4);
    out->coc_psm = ohacp_get_u16(p + 6);
    memcpy(out->device_id, p + 8, sizeof out->device_id);
    return out->rx_max_msg < OHACP_DEV_RX_MIN ? OHACP_E_RANGE : OHACP_OK;
}

void ohacp_info_write(ohacp_wr_t *w, const ohacp_info_t *in)
{
    ohacp_wr_u8(w, in->proto_major);
    ohacp_wr_u8(w, in->proto_minor);
    ohacp_wr_u8(w, in->flags);
    ohacp_wr_u8(w, in->component);
    ohacp_wr_u16(w, in->rx_max_msg);
    ohacp_wr_u16(w, in->coc_psm);
    ohacp_wr_bytes(w, in->device_id, sizeof in->device_id);
}

int ohacp_hello_req_read(const uint8_t *body, size_t len, ohacp_hello_req_t *out)
{
    ohacp_tlv_t t;
    int rc;
    if (len < OHACP_HELLO_REQ_LEN) {
        return OHACP_E_MALFORMED;
    }
    out->min_major = body[0];
    out->max_major = body[1];
    out->max_minor = body[2];
    out->client_rx_max = ohacp_get_u16(body + 3);
    out->client_name = NULL;
    out->client_name_len = 0;
    rc = ohacp_tlv_find(body + OHACP_HELLO_REQ_LEN, len - OHACP_HELLO_REQ_LEN, OHACP_TLV_CLIENT_NAME, &t);
    if (rc < 0) {
        return OHACP_E_MALFORMED;
    }
    if (rc == 1) {
        out->client_name = t.val;
        out->client_name_len = t.len > OHACP_CLIENT_NAME_MAX ? (uint8_t)OHACP_CLIENT_NAME_MAX : t.len;
    }
    if (out->min_major > out->max_major) {
        return OHACP_E_RANGE;
    }
    return OHACP_OK;
}

void ohacp_hello_req_write(ohacp_wr_t *w, const ohacp_hello_req_t *in)
{
    ohacp_wr_u8(w, in->min_major);
    ohacp_wr_u8(w, in->max_major);
    ohacp_wr_u8(w, in->max_minor);
    ohacp_wr_u16(w, in->client_rx_max);
    if (in->client_name != NULL && in->client_name_len > 0u) {
        uint8_t n = in->client_name_len > OHACP_CLIENT_NAME_MAX ? (uint8_t)OHACP_CLIENT_NAME_MAX
                                                                : in->client_name_len;
        ohacp_tlv_put(w, OHACP_TLV_CLIENT_NAME, 0, in->client_name, n);
    }
}

int ohacp_hello_rsp_read(const uint8_t *body, size_t len, ohacp_hello_rsp_t *out)
{
    if (len < OHACP_HELLO_RSP_LEN) {
        return OHACP_E_MALFORMED;
    }
    out->major = body[0];
    out->minor = body[1];
    out->dev_rx_max = ohacp_get_u16(body + 2);
    out->dev_tx_max = ohacp_get_u16(body + 4);
    out->max_outstanding = body[6];
    out->max_sessions = body[7];
    out->features = ohacp_get_u32(body + 8);
    if (out->max_outstanding == 0u || out->max_sessions == 0u || out->dev_rx_max < OHACP_DEV_RX_MIN ||
        out->dev_tx_max > OHACP_DEV_TX_MAX) {
        return OHACP_E_RANGE;
    }
    return OHACP_OK;
}

void ohacp_hello_rsp_write(ohacp_wr_t *w, const ohacp_hello_rsp_t *in)
{
    ohacp_wr_u8(w, in->major);
    ohacp_wr_u8(w, in->minor);
    ohacp_wr_u16(w, in->dev_rx_max);
    ohacp_wr_u16(w, in->dev_tx_max);
    ohacp_wr_u8(w, in->max_outstanding);
    ohacp_wr_u8(w, in->max_sessions);
    ohacp_wr_u32(w, in->features);
}

int ohacp_bind_result_read(const uint8_t *body, size_t len, ohacp_bind_result_t *out)
{
    if (len < 3u) {
        return OHACP_E_MALFORMED;
    }
    out->binding_id = body[0];
    out->status = body[1];
    out->permissions = body[2];
    return OHACP_OK;
}
