/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp/ohacp_msg_notice.h"

#include <string.h>

#include "ohacp/ohacp_result.h"

uint32_t ohacp_crc32(uint32_t crc, const uint8_t *data, size_t n)
{
    size_t i;
    crc = ~crc;
    for (i = 0; i < n; i++) {
        uint8_t b;
        crc ^= data[i];
        for (b = 0; b < 8u; b++) { /* bitwise: no table, a few hundred bytes at most per call */
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

uint32_t ohacp_notice_max_bytes(uint16_t max_ms)
{
    return (uint32_t)(max_ms / OHACP_NOTICE_FRAME_MS) * OHACP_NOTICE_FRAME_BYTES;
}

uint16_t ohacp_notice_ms(uint32_t total)
{
    uint32_t frames = total / OHACP_NOTICE_FRAME_BYTES;
    if (total % OHACP_NOTICE_FRAME_BYTES != 0u || frames * OHACP_NOTICE_FRAME_MS > 0xFFFFu) {
        return 0;
    }
    return (uint16_t)(frames * OHACP_NOTICE_FRAME_MS);
}

int ohacp_notice_state_read(const uint8_t *body, size_t len, ohacp_notice_state_t *out)
{
    if (len < OHACP_NOTICE_STATE_MIN) {
        return OHACP_E_MALFORMED;
    }
    memset(out, 0, sizeof *out);
    out->enabled = body[0];
    out->flags = body[1];
    out->clip_ms = ohacp_get_u16(body + 2);
    out->clip_crc = ohacp_get_u32(body + 4);
    out->lang_len = body[8];
    if (out->lang_len > OHACP_NOTICE_LANG_MAX || len < OHACP_NOTICE_STATE_MIN + (size_t)out->lang_len) {
        return OHACP_E_MALFORMED;
    }
    memcpy(out->lang, body + 9, out->lang_len);
    return OHACP_OK;
}

void ohacp_notice_state_write(ohacp_wr_t *w, const ohacp_notice_state_t *in)
{
    uint8_t n = in->lang_len > OHACP_NOTICE_LANG_MAX ? (uint8_t)OHACP_NOTICE_LANG_MAX : in->lang_len;
    ohacp_wr_u8(w, in->enabled);
    ohacp_wr_u8(w, in->flags);
    ohacp_wr_u16(w, in->clip_ms);
    ohacp_wr_u32(w, in->clip_crc);
    ohacp_wr_u8(w, n);
    ohacp_wr_bytes(w, in->lang, n);
}

int ohacp_notice_write_read(const uint8_t *body, size_t len, ohacp_notice_write_t *out)
{
    size_t hdr;
    if (len < OHACP_NOTICE_WRITE_HDR) {
        return OHACP_E_MALFORMED;
    }
    out->offset = ohacp_get_u32(body);
    out->total = ohacp_get_u32(body + 4);
    out->crc = ohacp_get_u32(body + 8);
    out->lang_len = body[12];
    hdr = OHACP_NOTICE_WRITE_HDR + (size_t)out->lang_len;
    if (out->lang_len > OHACP_NOTICE_LANG_MAX || len < hdr) {
        return OHACP_E_MALFORMED;
    }
    out->lang = body + OHACP_NOTICE_WRITE_HDR;
    out->data = body + hdr;
    out->data_len = len - hdr;
    return OHACP_OK;
}

void ohacp_notice_write_write(ohacp_wr_t *w, const ohacp_notice_write_t *in)
{
    uint8_t n = in->lang_len > OHACP_NOTICE_LANG_MAX ? (uint8_t)OHACP_NOTICE_LANG_MAX : in->lang_len;
    ohacp_wr_u32(w, in->offset);
    ohacp_wr_u32(w, in->total);
    ohacp_wr_u32(w, in->crc);
    ohacp_wr_u8(w, n);
    ohacp_wr_bytes(w, in->lang, n);
    ohacp_wr_bytes(w, in->data, in->data_len);
}

int ohacp_notice_evt_read(const uint8_t *body, size_t len, ohacp_notice_evt_t *out)
{
    if (len < OHACP_NOTICE_EVT_LEN) {
        return OHACP_E_MALFORMED;
    }
    out->recording_id = ohacp_get_u32(body);
    out->result = body[4];
    return OHACP_OK;
}

void ohacp_notice_evt_write(ohacp_wr_t *w, const ohacp_notice_evt_t *in)
{
    ohacp_wr_u32(w, in->recording_id);
    ohacp_wr_u8(w, in->result);
}
