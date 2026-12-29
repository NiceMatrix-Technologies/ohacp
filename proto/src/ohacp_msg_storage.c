/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp/ohacp_msg_storage.h"

#include <string.h>

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"
#include "ohacp/ohacp_tlv.h"

void ohacp_rec_entry_write(ohacp_wr_t *w, const ohacp_rec_entry_t *in)
{
    ohacp_wr_u32(w, in->recording_id);
    ohacp_wr_u8(w, in->state);
    ohacp_wr_u8(w, in->retention);
    ohacp_wr_u8(w, in->layout);
    ohacp_wr_u8(w, in->track_count);
    ohacp_wr_u16(w, in->segments);
    ohacp_wr_u32(w, in->start_utc_s);
    ohacp_wr_u32(w, in->duration_ms);
    ohacp_wr_u32(w, in->stored_bytes);
}

int ohacp_rec_entry_read(ohacp_rd_t *r, ohacp_rec_entry_t *out)
{
    out->recording_id = ohacp_rd_u32(r);
    out->state = ohacp_rd_u8(r);
    out->retention = ohacp_rd_u8(r);
    out->layout = ohacp_rd_u8(r);
    out->track_count = ohacp_rd_u8(r);
    out->segments = ohacp_rd_u16(r);
    out->start_utc_s = ohacp_rd_u32(r);
    out->duration_ms = ohacp_rd_u32(r);
    out->stored_bytes = ohacp_rd_u32(r);
    return r->err ? OHACP_E_MALFORMED : OHACP_OK;
}

size_t ohacp_seg_record_len(uint8_t track_count)
{
    return 5u + (size_t)track_count * (OHACP_TRACK_DESC_LEN + 4u) + 1u;
}

void ohacp_seg_record_write(ohacp_wr_t *w, const ohacp_seg_record_t *in)
{
    uint8_t i;
    ohacp_segment_body_write(w, &in->start);
    ohacp_wr_u8(w, in->end_reason);
    for (i = 0; i < in->start.track_count && i < OHACP_TRACKS_MAX; i++) {
        ohacp_wr_u32(w, in->end_seq[i]);
    }
}

int ohacp_seg_record_read(ohacp_rd_t *r, uint32_t recording_id, ohacp_seg_record_t *out)
{
    uint8_t i;
    memset(out, 0, sizeof *out);
    out->start.recording_id = recording_id;
    if (ohacp_segment_body_read(r, &out->start) != OHACP_OK) {
        return OHACP_E_MALFORMED;
    }
    out->end_reason = ohacp_rd_u8(r);
    for (i = 0; i < out->start.track_count; i++) {
        out->end_seq[i] = ohacp_rd_u32(r);
        if (out->end_seq[i] != OHACP_SEQ_OPEN && out->end_seq[i] < out->start.tracks[i].first_seq) {
            return OHACP_E_MALFORMED;
        }
    }
    return r->err ? OHACP_E_MALFORMED : OHACP_OK;
}

static int range_read(const ohacp_tlv_t *t, ohacp_seq_range_t *g)
{
    if (t->len < OHACP_RETAINED_LEN || t->val[0] >= OHACP_TRACKS_MAX) {
        return OHACP_E_MALFORMED;
    }
    g->track = t->val[0];
    g->from = ohacp_get_u32(t->val + 1);
    g->to = ohacp_get_u32(t->val + 5);
    return g->to > g->from ? OHACP_OK : OHACP_E_MALFORMED;
}

int ohacp_call_number_read(const uint8_t *body, size_t len, ohacp_call_number_t *out)
{
    if (len < 2u || len > 1u + OHACP_CALL_NUMBER_MAX) {
        return OHACP_E_MALFORMED;
    }
    out->direction = body[0];
    out->len = (uint8_t)(len - 1u);
    memcpy(out->number, body + 1, len - 1u);
    return OHACP_OK;
}

void ohacp_call_number_write(ohacp_wr_t *w, const ohacp_call_number_t *in)
{
    ohacp_wr_u8(w, in->direction);
    ohacp_wr_bytes(w, in->number, in->len);
}

int ohacp_call_number_valid(const uint8_t *number, size_t len)
{
    size_t i;
    for (i = 0; i < len; i++) {
        if ((number[i] < '0' || number[i] > '9') && number[i] != '+' && number[i] != '*' && number[i] != '#') {
            return 0;
        }
    }
    return len > 0u && len <= OHACP_CALL_NUMBER_MAX;
}

int ohacp_info_rsp_read(const uint8_t *body, size_t len, ohacp_info_rsp_t *out)
{
    ohacp_rd_t r;
    ohacp_seg_record_t tmp;
    ohacp_tlv_iter_t it;
    ohacp_tlv_t t;
    ohacp_seq_range_t g;
    uint8_t i;
    int rc;
    ohacp_rd_init(&r, body, len);
    out->recording_id = ohacp_rd_u32(&r);
    out->more = ohacp_rd_u8(&r);
    out->count = ohacp_rd_u8(&r);
    out->nsegs = 0;
    out->nretained = 0;
    out->truncated = 0;
    out->number.len = 0;
    if (r.err) {
        return OHACP_E_MALFORMED;
    }
    for (i = 0; i < out->count; i++) {
        ohacp_seg_record_t *dst = out->nsegs < OHACP_INFO_SEGS_MAX ? &out->segs[out->nsegs] : &tmp;
        if (ohacp_seg_record_read(&r, out->recording_id, dst) != OHACP_OK) {
            return OHACP_E_MALFORMED;
        }
        if (dst == &tmp) {
            out->truncated = 1;
        } else {
            out->nsegs++;
        }
    }
    ohacp_tlv_iter_init(&it, body + r.pos, len - r.pos);
    while ((rc = ohacp_tlv_next(&it, &t)) == 1) {
        if (t.num == OHACP_TLV_CALL_NUMBER && out->number.len == 0u) {
            if (ohacp_call_number_read(t.val, t.len, &out->number) != OHACP_OK) {
                out->number.len = 0; /* no reason to lose the recording */
            }
            continue;
        }
        if (t.num != OHACP_TLV_RETAINED) {
            continue;
        }
        if (range_read(&t, &g) != OHACP_OK) {
            return OHACP_E_MALFORMED;
        }
        if (out->nretained < OHACP_INFO_RANGES_MAX) {
            out->retained[out->nretained++] = g;
        } else {
            out->truncated = 1;
        }
    }
    return rc < 0 ? OHACP_E_MALFORMED : OHACP_OK;
}

void ohacp_retained_write(ohacp_wr_t *w, const ohacp_seq_range_t *g)
{
    uint8_t v[OHACP_RETAINED_LEN];
    v[0] = g->track;
    ohacp_put_u32(v + 1, g->from);
    ohacp_put_u32(v + 5, g->to);
    ohacp_tlv_put(w, OHACP_TLV_RETAINED, 0, v, sizeof v);
}

void ohacp_call_number_tlv(ohacp_wr_t *w, const ohacp_call_number_t *in)
{
    uint8_t v[1u + OHACP_CALL_NUMBER_MAX];
    v[0] = in->direction;
    memcpy(v + 1, in->number, in->len);
    ohacp_tlv_put(w, OHACP_TLV_CALL_NUMBER, 0, v, (uint8_t)(1u + in->len));
}

int ohacp_fetch_req_read(const uint8_t *body, size_t len, ohacp_fetch_req_t *out)
{
    ohacp_rd_t r;
    ohacp_rd_init(&r, body, len);
    out->recording_id = ohacp_rd_u32(&r);
    out->tracks = (uint8_t)(ohacp_rd_u8(&r) & ((1u << OHACP_TRACKS_MAX) - 1u)); /* others: reserved */
    out->from = ohacp_rd_u32(&r);
    out->to = ohacp_rd_u32(&r);
    if (r.err || out->tracks == 0u || out->to <= out->from) {
        return OHACP_E_MALFORMED;
    }
    return OHACP_OK;
}

void ohacp_fetch_req_write(ohacp_wr_t *w, const ohacp_fetch_req_t *in)
{
    ohacp_wr_u32(w, in->recording_id);
    ohacp_wr_u8(w, in->tracks);
    ohacp_wr_u32(w, in->from);
    ohacp_wr_u32(w, in->to);
}

void ohacp_storage_state_write(ohacp_wr_t *w, const ohacp_storage_state_t *in)
{
    ohacp_wr_u32(w, in->free_bytes);
    ohacp_wr_u8(w, in->flags);
}

int ohacp_storage_state_read(const uint8_t *body, size_t len, ohacp_storage_state_t *out)
{
    ohacp_rd_t r;
    ohacp_rd_init(&r, body, len);
    out->free_bytes = ohacp_rd_u32(&r);
    out->flags = ohacp_rd_u8(&r);
    return r.err ? OHACP_E_MALFORMED : OHACP_OK;
}
