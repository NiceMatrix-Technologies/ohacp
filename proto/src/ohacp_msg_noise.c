/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp/ohacp_msg_noise.h"

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

int ohacp_noise_set_read(const uint8_t *body, size_t len, ohacp_noise_state_t *out)
{
    if (len < OHACP_NOISE_SET_LEN) {
        return OHACP_E_MALFORMED;
    }
    out->listen = body[0];
    out->level = body[1];
    out->uplink_nr = body[2];
    out->flags = 0;
    return OHACP_OK;
}

int ohacp_noise_state_read(const uint8_t *body, size_t len, ohacp_noise_state_t *out)
{
    if (len < OHACP_NOISE_STATE_LEN || ohacp_noise_set_read(body, len, out) != OHACP_OK) {
        return OHACP_E_MALFORMED;
    }
    out->flags = body[3];
    return OHACP_OK;
}

void ohacp_noise_set_write(ohacp_wr_t *w, const ohacp_noise_state_t *in)
{
    ohacp_wr_u8(w, in->listen);
    ohacp_wr_u8(w, in->level);
    ohacp_wr_u8(w, in->uplink_nr);
}

void ohacp_noise_state_write(ohacp_wr_t *w, const ohacp_noise_state_t *in)
{
    ohacp_noise_set_write(w, in);
    ohacp_wr_u8(w, in->flags);
}

uint8_t ohacp_noise_check(const ohacp_noise_cap_t *cap, const ohacp_noise_state_t *req)
{
    uint8_t levels;
    if (req->listen > OHACP_LISTEN_TRANSPARENCY || req->uplink_nr > 1u) {
        return OHACP_ST_INVALID_PARAM;
    }
    if ((req->listen == OHACP_LISTEN_ANC && (cap->modes & OHACP_NOISECAP_ANC) == 0u) ||
        (req->listen == OHACP_LISTEN_TRANSPARENCY && (cap->modes & OHACP_NOISECAP_TRANSPARENCY) == 0u) ||
        (req->uplink_nr && (cap->modes & OHACP_NOISECAP_UPLINK_NR) == 0u)) {
        return OHACP_ST_UNSUPPORTED;
    }
    levels = req->listen == OHACP_LISTEN_ANC ? cap->anc_levels
             : req->listen == OHACP_LISTEN_TRANSPARENCY ? cap->transparency_levels : 0u;
    if (req->level > (levels == 0u ? (req->listen == OHACP_LISTEN_OFF ? 0u : 1u) : levels)) {
        return OHACP_ST_UNSUPPORTED;
    }
    return OHACP_ST_OK;
}
