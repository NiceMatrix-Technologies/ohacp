/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp/ohacp_msg_anc.h"

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

int ohacp_anc_measure_read(const uint8_t *body, size_t len, ohacp_anc_measure_t *out)
{
    if (len < OHACP_ANC_MEASURE_LEN) {
        return OHACP_E_MALFORMED;
    }
    out->stimulus = body[0];
    out->flags = body[1];
    out->repeats = body[2];
    out->duration_ms = ohacp_get_u16(body + 4);
    out->pause_ms = ohacp_get_u16(body + 6);
    out->start_hz = ohacp_get_u16(body + 8);
    out->amplitude = ohacp_get_u16(body + 10);
    out->growth = ohacp_get_u32(body + 12);
    return OHACP_OK;
}

void ohacp_anc_measure_write(ohacp_wr_t *w, const ohacp_anc_measure_t *in)
{
    ohacp_wr_u8(w, in->stimulus);
    ohacp_wr_u8(w, in->flags);
    ohacp_wr_u8(w, in->repeats);
    ohacp_wr_u8(w, 0);
    ohacp_wr_u16(w, in->duration_ms);
    ohacp_wr_u16(w, in->pause_ms);
    ohacp_wr_u16(w, in->start_hz);
    ohacp_wr_u16(w, in->amplitude);
    ohacp_wr_u32(w, in->growth);
}

int ohacp_anc_measure_ok(const ohacp_anc_measure_t *m, uint32_t rate_hz)
{
    if (m->duration_ms < 100u || m->duration_ms > 60000u) {
        return 0;
    }
    if (m->stimulus == OHACP_STIMULUS_SILENT) {
        return m->repeats == 1u && m->pause_ms == 0u && m->start_hz == 0u && m->amplitude == 0u && m->growth == 0u;
    }
    return m->stimulus == OHACP_STIMULUS_SWEEP && (m->flags & OHACP_MEASUREFLAG_KEEP_LISTENING) == 0u &&
           m->repeats >= 1u && m->repeats <= 16u && m->pause_ms <= 5000u && m->start_hz >= 1u &&
           2u * (uint32_t)m->start_hz < rate_hz &&
           m->amplitude >= 1u && m->amplitude <= 32767u;
}

int ohacp_anc_load_read(const uint8_t *body, size_t len, ohacp_anc_load_t *out)
{
    if (len <= OHACP_ANC_LOAD_HDR) {
        return OHACP_E_MALFORMED;
    }
    out->offset = ohacp_get_u16(body);
    out->total = ohacp_get_u16(body + 2);
    out->data = body + OHACP_ANC_LOAD_HDR;
    out->len = len - OHACP_ANC_LOAD_HDR;
    if (out->total < OHACP_ANC_LOAD_MIN || out->total > OHACP_ANC_LOAD_MAX || out->offset >= out->total ||
        out->len > (size_t)(out->total - out->offset)) {
        return OHACP_E_MALFORMED;
    }
    return OHACP_OK;
}

void ohacp_anc_load_write(ohacp_wr_t *w, const ohacp_anc_load_t *in)
{
    ohacp_wr_u16(w, in->offset);
    ohacp_wr_u16(w, in->total);
    ohacp_wr_bytes(w, in->data, in->len);
}
