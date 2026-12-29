/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp/ohacp_audio.h"

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

uint8_t ohacp_audio_hdr_byte(uint8_t kind, uint8_t track, uint8_t n)
{
    return (uint8_t)(((kind & 0x3u) << 6) | ((track & 0x3u) << 4) | (n & 0xFu));
}

static void split_hdr(uint8_t hdr, ohacp_audio_msg_t *out)
{
    out->kind = (uint8_t)(hdr >> 6);
    out->track = (uint8_t)((hdr >> 4) & 0x3u);
    out->n = (uint8_t)(hdr & 0xFu);
}

int ohacp_audio_parse_live(const uint8_t *msg, size_t len, ohacp_audio_msg_t *out)
{
    if (len < OHACP_LIVE_HDR_LEN) {
        return OHACP_E_MALFORMED;
    }
    split_hdr(msg[0], out);
    out->handle = 0;
    out->seq = ohacp_get_u16(msg + 1);
    out->body = msg + OHACP_LIVE_HDR_LEN;
    out->body_len = len - OHACP_LIVE_HDR_LEN;
    return OHACP_OK;
}

int ohacp_audio_parse_bulk(const uint8_t *msg, size_t len, ohacp_audio_msg_t *out)
{
    if (len < OHACP_BULK_HDR_LEN) {
        return OHACP_E_MALFORMED;
    }
    split_hdr(msg[0], out);
    if (out->kind == OHACP_KIND_META) {
        return OHACP_E_MALFORMED;
    }
    out->handle = msg[1];
    out->seq = ohacp_get_u32(msg + 2);
    out->body = msg + OHACP_BULK_HDR_LEN;
    out->body_len = len - OHACP_BULK_HDR_LEN;
    return OHACP_OK;
}

void ohacp_audio_write_live_hdr(ohacp_wr_t *w, uint8_t kind, uint8_t track, uint8_t n,
                                uint16_t seq16)
{
    ohacp_wr_u8(w, ohacp_audio_hdr_byte(kind, track, n));
    ohacp_wr_u16(w, seq16);
}

void ohacp_audio_write_bulk_hdr(ohacp_wr_t *w, uint8_t kind, uint8_t track, uint8_t n,
                                uint8_t handle, uint32_t seq)
{
    ohacp_wr_u8(w, ohacp_audio_hdr_byte(kind, track, n));
    ohacp_wr_u8(w, handle);
    ohacp_wr_u32(w, seq);
}

int ohacp_audio_count(const ohacp_audio_msg_t *m, uint16_t *count)
{
    if ((m->kind != OHACP_KIND_GAP && m->kind != OHACP_KIND_SILENCE) || m->body_len < 2u) {
        return OHACP_E_MALFORMED;
    }
    *count = ohacp_get_u16(m->body);
    return OHACP_OK;
}

int ohacp_audio_position(const ohacp_audio_msg_t *m, ohacp_position_t *out)
{
    if (m->kind != OHACP_KIND_META || m->n != OHACP_META_POSITION ||
        m->body_len < OHACP_META_POSITION_LEN) {
        return OHACP_E_MALFORMED;
    }
    out->recording_id = ohacp_get_u32(m->body);
    out->segment = ohacp_get_u16(m->body + 4);
    out->seq = ohacp_get_u32(m->body + 6);
    if ((out->seq & 0xFFFFu) != (m->seq & 0xFFFFu)) {
        return OHACP_E_MALFORMED;
    }
    return OHACP_OK;
}

void ohacp_audio_write_position(ohacp_wr_t *w, uint8_t track, const ohacp_position_t *pos)
{
    ohacp_audio_write_live_hdr(w, OHACP_KIND_META, track, OHACP_META_POSITION,
                               (uint16_t)(pos->seq & 0xFFFFu));
    ohacp_wr_u32(w, pos->recording_id);
    ohacp_wr_u16(w, pos->segment);
    ohacp_wr_u32(w, pos->seq);
}

int ohacp_audio_anchor(const ohacp_audio_msg_t *m, uint64_t *anchor_us)
{
    if (m->kind != OHACP_KIND_META || m->n != OHACP_META_TIME_ANCHOR ||
        m->body_len < OHACP_META_ANCHOR_LEN) {
        return OHACP_E_MALFORMED;
    }
    *anchor_us = (uint64_t)ohacp_get_u32(m->body) | ((uint64_t)ohacp_get_u32(m->body + 4) << 32);
    return OHACP_OK;
}

void ohacp_frame_iter_init(ohacp_frame_iter_t *it, const ohacp_audio_msg_t *m, uint16_t frame_bytes)
{
    it->p = m->body;
    it->len = (m->kind == OHACP_KIND_FRAMES) ? m->body_len : 0u;
    it->pos = 0;
    it->frame_bytes = frame_bytes;
    it->left = (m->kind == OHACP_KIND_FRAMES) ? (uint8_t)(m->n + 1u) : 0u;
}

int ohacp_frame_next(ohacp_frame_iter_t *it, const uint8_t **frame, size_t *frame_len)
{
    size_t rest = it->len - it->pos, n;
    if (it->left == 0u) {
        return it->pos == it->len ? 0 : OHACP_E_MALFORMED; /* no trailing bytes allowed */
    }
    if (it->frame_bytes != 0u) {
        n = it->frame_bytes;
    } else {
        if (rest < 1u) {
            return OHACP_E_MALFORMED;
        }
        n = it->p[it->pos];
        it->pos++;
        rest--;
    }
    if (n > rest) {
        return OHACP_E_MALFORMED;
    }
    *frame = it->p + it->pos;
    *frame_len = n;
    it->pos += n;
    it->left--;
    return 1;
}

uint32_t ohacp_seq_extend(uint32_t next, uint16_t seq16)
{
    return next + (uint32_t)((uint16_t)(seq16 - (uint16_t)(next & 0xFFFFu)));
}
