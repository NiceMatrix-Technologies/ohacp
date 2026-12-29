/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp/ohacp_msg_sync.h"

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"
#include "ohacp/ohacp_tlv.h"

int ohacp_ack_commit_read(const uint8_t *body, size_t len, ohacp_ack_commit_t *out)
{
    ohacp_rd_t r;
    ohacp_tlv_iter_t it;
    ohacp_tlv_t t;
    uint8_t i;
    int rc;
    ohacp_rd_init(&r, body, len);
    out->recording_id = ohacp_rd_u32(&r);
    out->count = ohacp_rd_u8(&r);
    if (r.err || out->count == 0u || out->count > OHACP_TRACKS_MAX) {
        return OHACP_E_MALFORMED;
    }
    for (i = 0; i < out->count; i++) {
        out->track[i] = ohacp_rd_u8(&r);
        out->next_seq[i] = ohacp_rd_u32(&r);
        if (out->track[i] >= OHACP_TRACKS_MAX) {
            return OHACP_E_MALFORMED;
        }
    }
    if (r.err) {
        return OHACP_E_MALFORMED;
    }
    out->nranges = 0;
    ohacp_tlv_iter_init(&it, body + r.pos, len - r.pos);
    while ((rc = ohacp_tlv_next(&it, &t)) == 1) {
        if (t.num != OHACP_TLV_ACK_RANGE) {
            continue;
        }
        if (t.len < 9u || t.val[0] >= OHACP_TRACKS_MAX) {
            return OHACP_E_MALFORMED;
        }
        if (out->nranges < OHACP_ACK_RANGES_MAX) {
            ohacp_seq_range_t *g = &out->ranges[out->nranges++];
            g->track = t.val[0];
            g->from = ohacp_get_u32(t.val + 1);
            g->to = ohacp_get_u32(t.val + 5);
            if (g->to <= g->from) {
                return OHACP_E_MALFORMED;
            }
        }
    }
    return rc < 0 ? OHACP_E_MALFORMED : OHACP_OK;
}

void ohacp_ack_commit_write(ohacp_wr_t *w, const ohacp_ack_commit_t *in)
{
    uint8_t i, v[9];
    ohacp_wr_u32(w, in->recording_id);
    ohacp_wr_u8(w, in->count);
    for (i = 0; i < in->count && i < OHACP_TRACKS_MAX; i++) {
        ohacp_wr_u8(w, in->track[i]);
        ohacp_wr_u32(w, in->next_seq[i]);
    }
    for (i = 0; i < in->nranges && i < OHACP_ACK_RANGES_MAX; i++) {
        v[0] = in->ranges[i].track;
        ohacp_put_u32(v + 1, in->ranges[i].from);
        ohacp_put_u32(v + 5, in->ranges[i].to);
        ohacp_tlv_put(w, OHACP_TLV_ACK_RANGE, 0, v, sizeof v);
    }
}
