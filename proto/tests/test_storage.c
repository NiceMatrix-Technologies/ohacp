/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Storage message bodies (spec 5.6): LIST records, INFO segment records and RETAINED, FETCH. */
#include <string.h>

#include "ohacp/ohacp_msg_storage.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"
#include "ohacp/ohacp_tlv.h"
#include "ohacp_test.h"

static void test_entry(void)
{
    ohacp_rec_entry_t a = {0x01020304u, OHACP_RECSTATE_STOPPED, OHACP_RETAIN_SPOOL, OHACP_LAYOUT_DUAL,
                           2, 3, 1765000000u, 61000u, 9000u};
    ohacp_rec_entry_t b;
    uint8_t buf[32];
    ohacp_wr_t w;
    ohacp_rd_t r;
    ohacp_wr_init(&w, buf, sizeof buf);
    ohacp_rec_entry_write(&w, &a);
    CHECK(w.pos == OHACP_REC_ENTRY_LEN);
    ohacp_rd_init(&r, buf, w.pos);
    CHECK(ohacp_rec_entry_read(&r, &b) == OHACP_OK);
    CHECK(b.recording_id == a.recording_id && b.state == a.state && b.retention == a.retention);
    CHECK(b.layout == a.layout && b.track_count == a.track_count && b.segments == a.segments);
    CHECK(b.start_utc_s == a.start_utc_s && b.duration_ms == a.duration_ms);
    CHECK(b.stored_bytes == a.stored_bytes);
    ohacp_rd_init(&r, buf, w.pos - 1u);
    CHECK(ohacp_rec_entry_read(&r, &b) == OHACP_E_MALFORMED);
}

static void seg(ohacp_seg_record_t *g, uint16_t number, uint8_t tracks, uint32_t first, uint32_t end)
{
    uint8_t i;
    memset(g, 0, sizeof *g);
    g->start.segment = number;
    g->start.layout = tracks == 2u ? OHACP_LAYOUT_DUAL : OHACP_LAYOUT_UPLINK;
    g->start.track_count = tracks;
    for (i = 0; i < tracks; i++) {
        g->start.tracks[i].track = i;
        g->start.tracks[i].codec = OHACP_CODEC_IMA_ADPCM;
        g->start.tracks[i].spf = 160;
        g->start.tracks[i].frame_bytes = 84;
        g->start.tracks[i].first_seq = first;
        g->end_seq[i] = end;
    }
    g->end_reason = end == OHACP_SEQ_OPEN ? 0u : OHACP_SEGEND_CONFIG_CHANGE;
}

static void test_info(void)
{
    static ohacp_info_rsp_t info;
    ohacp_seg_record_t a, b;
    ohacp_seq_range_t g = {1, 40, 50};
    uint8_t buf[256];
    ohacp_wr_t w;
    ohacp_wr_init(&w, buf, sizeof buf);
    ohacp_wr_u32(&w, 9);
    ohacp_wr_u8(&w, 1); /* more */
    ohacp_wr_u8(&w, 2); /* count */
    seg(&a, 0, 2, 0, 50);
    seg(&b, 1, 1, 50, OHACP_SEQ_OPEN);
    ohacp_seg_record_write(&w, &a);
    CHECK(w.pos == OHACP_INFO_HDR_LEN + ohacp_seg_record_len(2));
    ohacp_seg_record_write(&w, &b);
    ohacp_retained_write(&w, &g);
    ohacp_tlv_put(&w, 0x55, 0, "x", 1); /* unknown TLV: skipped */
    CHECK(!w.err);
    CHECK(ohacp_info_rsp_read(buf, w.pos, &info) == OHACP_OK);
    CHECK(info.recording_id == 9 && info.more == 1 && info.count == 2 && info.nsegs == 2);
    CHECK(info.segs[0].start.recording_id == 9 && info.segs[0].end_seq[1] == 50);
    CHECK(info.segs[1].start.track_count == 1 && info.segs[1].end_seq[0] == OHACP_SEQ_OPEN);
    CHECK(info.nretained == 1 && info.retained[0].track == 1 && info.retained[0].to == 50);
    /* malformed: end before first, truncated record, empty range */
    buf[OHACP_INFO_HDR_LEN + ohacp_seg_record_len(2) - 4u] = 0;
    CHECK(ohacp_info_rsp_read(buf, w.pos, &info) == OHACP_OK); /* end_seq 0 of track 1 >= first 0 */
    CHECK(ohacp_info_rsp_read(buf, OHACP_INFO_HDR_LEN + 10u, &info) == OHACP_E_MALFORMED);
    g.to = 40;
    ohacp_wr_init(&w, buf, sizeof buf);
    ohacp_wr_u32(&w, 9);
    ohacp_wr_u16(&w, 0);
    ohacp_retained_write(&w, &g);
    CHECK(ohacp_info_rsp_read(buf, w.pos, &info) == OHACP_E_MALFORMED);
}

static void test_fetch(void)
{
    ohacp_fetch_req_t a = {7, 3, 100, OHACP_FETCH_TO_END}, b;
    ohacp_storage_state_t s = {12345, 1}, t;
    uint8_t buf[16];
    ohacp_wr_t w;
    ohacp_wr_init(&w, buf, sizeof buf);
    ohacp_fetch_req_write(&w, &a);
    CHECK(w.pos == OHACP_FETCH_REQ_LEN);
    CHECK(ohacp_fetch_req_read(buf, w.pos, &b) == OHACP_OK);
    CHECK(b.recording_id == 7 && b.tracks == 3 && b.from == 100 && b.to == OHACP_FETCH_TO_END);
    buf[4] = 0xF1; /* bits 4-7 are reserved: ignored (spec 1.4) */
    CHECK(ohacp_fetch_req_read(buf, w.pos, &b) == OHACP_OK && b.tracks == 1);
    buf[4] = 0x10;
    CHECK(ohacp_fetch_req_read(buf, w.pos, &b) == OHACP_E_MALFORMED);
    buf[4] = 0;
    CHECK(ohacp_fetch_req_read(buf, w.pos, &b) == OHACP_E_MALFORMED);
    a.to = a.from;
    ohacp_wr_init(&w, buf, sizeof buf);
    ohacp_fetch_req_write(&w, &a);
    CHECK(ohacp_fetch_req_read(buf, w.pos, &b) == OHACP_E_MALFORMED);
    ohacp_wr_init(&w, buf, sizeof buf);
    ohacp_storage_state_write(&w, &s);
    CHECK(ohacp_storage_state_read(buf, w.pos, &t) == OHACP_OK && t.free_bytes == 12345 && t.flags);
    CHECK(ohacp_storage_state_read(buf, 4, &t) == OHACP_E_MALFORMED);
}

int main(void)
{
    test_entry();
    test_info();
    test_fetch();
    return ohacp_test_report("storage");
}
