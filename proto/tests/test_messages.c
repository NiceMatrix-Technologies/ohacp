/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Message body codecs (spec 2.3, 3.4, 4.4, 5.1, 5.5, 5.10): round trips and malformed input. */
#include <string.h>

#include "ohacp/ohacp_msg_recording.h"
#include "ohacp/ohacp_msg_session.h"
#include "ohacp/ohacp_msg_sync.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"
#include "ohacp_test.h"

static void test_session(void)
{
    uint8_t buf[64];
    ohacp_info_t info = {1, 0, OHACP_INFO_FLAG_COC, OHACP_COMPONENT_LEFT, 128, 0x0081, {1, 2, 3, 4, 5, 6, 7, 8}}, i2;
    ohacp_hello_req_t q = {1, 1, 0, 4096, (const uint8_t *)"NiceRecorder-Example", 20}, q2;
    ohacp_hello_rsp_t s;
    ohacp_bind_result_t b;
    ohacp_wr_t w;
    size_t n;

    ohacp_wr_init(&w, buf, sizeof buf);
    ohacp_info_write(&w, &info);
    CHECK(w.pos == OHACP_INFO_LEN);
    CHECK(ohacp_info_read(buf, w.pos, &i2) == OHACP_OK);
    CHECK(i2.coc_psm == 0x0081 && i2.component == OHACP_COMPONENT_LEFT && i2.device_id[7] == 8);
    CHECK(ohacp_info_read(buf, 15, &i2) == OHACP_E_MALFORMED);
    buf[4] = 10;
    buf[5] = 0;
    CHECK(ohacp_info_read(buf, 16, &i2) == OHACP_E_RANGE);

    ohacp_wr_init(&w, buf, sizeof buf);
    ohacp_hello_req_write(&w, &q);
    CHECK(ohacp_hello_req_read(buf, w.pos, &q2) == OHACP_OK);
    CHECK(q2.client_rx_max == 4096 && q2.client_name_len == 20 && memcmp(q2.client_name, "Nice", 4) == 0);

    /* Body of spec vector V2 (HELLO response). */
    n = ohacp_test_hex("01 00 80 00 f4 00 01 02 0f 01 00 00", buf, sizeof buf);
    CHECK(ohacp_hello_rsp_read(buf, n, &s) == OHACP_OK);
    CHECK(s.major == 1 && s.dev_rx_max == 128 && s.dev_tx_max == 244 && s.max_sessions == 2 && s.features == 0x10Fu);
    ohacp_wr_init(&w, buf + 16, 32);
    ohacp_hello_rsp_write(&w, &s);
    CHECK_MEM(buf + 16, w.pos, buf, n);
    buf[6] = 0; /* max_outstanding 0 */
    CHECK(ohacp_hello_rsp_read(buf, n, &s) == OHACP_E_RANGE);
    CHECK(ohacp_hello_rsp_read(buf, 11, &s) == OHACP_E_MALFORMED);

    n = ohacp_test_hex("01 00 07", buf, sizeof buf);
    CHECK(ohacp_bind_result_read(buf, n, &b) == OHACP_OK && b.permissions == 7);
}

static void test_codes(void)
{
    CHECK(ohacp_samples_per_frame(OHACP_RATE_16000, OHACP_DUR_7_5MS) == 120);
    CHECK(ohacp_samples_per_frame(OHACP_RATE_16000, OHACP_DUR_20MS) == 320);
    CHECK(ohacp_samples_per_frame(OHACP_RATE_8000, OHACP_DUR_7_5MS) == 60);
    CHECK(ohacp_samples_per_frame(OHACP_RATE_48000, OHACP_DUR_60MS) == 2880);
    CHECK(ohacp_samples_per_frame(OHACP_RATE_12000, OHACP_DUR_7_5MS) == 90);
    CHECK(ohacp_samples_per_frame(6, OHACP_DUR_20MS) == 0);
    CHECK(ohacp_samples_per_frame(OHACP_RATE_8000, 5) == 0);
}

static void test_recording(void)
{
    uint8_t buf[160];
    ohacp_start_req_t st = {OHACP_RETAIN_SPOOL, 1, 2, {{OHACP_LAYOUT_DUAL, OHACP_CODEC_MSBC, OHACP_RATE_16000, OHACP_DUR_7_5MS, 0},
                                                    {OHACP_LAYOUT_MIX, OHACP_CODEC_IMA_ADPCM, OHACP_RATE_8000, OHACP_DUR_20MS, 0}}},
                     st2;
    ohacp_segment_started_t seg, seg2;
    ohacp_segment_ended_t end, end2;
    ohacp_recording_state_t rs;
    ohacp_call_state_t cs;
    ohacp_buffer_state_t bs;
    ohacp_wr_t w;

    ohacp_wr_init(&w, buf, sizeof buf);
    ohacp_start_req_write(&w, &st);
    CHECK(w.pos == 3 + 2 * OHACP_STREAM_CONFIG_LEN);
    CHECK(ohacp_start_req_read(buf, w.pos, &st2) == OHACP_OK);
    CHECK(st2.count == 2 && st2.prefs[1].codec == OHACP_CODEC_IMA_ADPCM && st2.retention == OHACP_RETAIN_SPOOL);
    CHECK(ohacp_start_req_read(buf, w.pos - 1, &st2) == OHACP_E_MALFORMED);
    buf[2] = 9;
    CHECK(ohacp_start_req_read(buf, w.pos, &st2) == OHACP_E_MALFORMED);

    memset(&seg, 0, sizeof seg);
    seg.recording_id = 7;
    seg.segment = 2;
    seg.reason = OHACP_SEGSTART_DOWNGRADE;
    seg.layout = OHACP_LAYOUT_DUAL;
    seg.track_count = 2;
    seg.tracks[0].track = 0;
    seg.tracks[0].source = OHACP_SOURCE_UPLINK;
    seg.tracks[0].codec = OHACP_CODEC_MSBC;
    seg.tracks[0].rate = OHACP_RATE_16000;
    seg.tracks[0].spf = 120;
    seg.tracks[0].frame_bytes = 57;
    seg.tracks[0].flags = OHACP_TRACK_FLAG_ENCRYPTED | OHACP_TRACK_FLAG_ANCHOR_VALID;
    seg.tracks[0].first_seq = 1000;
    seg.tracks[0].anchor_us = 123456789012ull;
    seg.tracks[1] = seg.tracks[0];
    seg.tracks[1].track = 1;
    seg.tracks[1].source = OHACP_SOURCE_DOWNLINK;
    ohacp_wr_init(&w, buf, sizeof buf);
    ohacp_segment_started_write(&w, &seg);
    CHECK(w.pos == 9 + 2 * OHACP_TRACK_DESC_LEN);
    CHECK(ohacp_segment_started_read(buf, w.pos, &seg2) == OHACP_OK);
    CHECK(seg2.tracks[1].source == OHACP_SOURCE_DOWNLINK && seg2.tracks[1].anchor_us == 123456789012ull);
    CHECK(ohacp_segment_track_index(&seg2, 1) == 1 && ohacp_segment_track_index(&seg2, 3) == -1);
    CHECK(ohacp_segment_started_read(buf, w.pos - 1, &seg2) == OHACP_E_MALFORMED);
    buf[9 + OHACP_TRACK_DESC_LEN] = 0; /* duplicate track number */
    CHECK(ohacp_segment_started_read(buf, w.pos, &seg2) == OHACP_E_MALFORMED);

    memset(&end, 0, sizeof end);
    end.recording_id = 7;
    end.segment = 2;
    end.reason = OHACP_SEGEND_CALL_END;
    end.track_count = 2;
    end.track[1] = 1;
    end.end_seq[0] = 5000;
    end.end_seq[1] = 5001;
    ohacp_wr_init(&w, buf, sizeof buf);
    ohacp_segment_ended_write(&w, &end);
    CHECK(ohacp_segment_ended_read(buf, w.pos, &end2) == OHACP_OK && end2.end_seq[1] == 5001);
    buf[7] = 5;
    CHECK(ohacp_segment_ended_read(buf, w.pos, &end2) == OHACP_E_MALFORMED);

    CHECK(ohacp_call_state_read((const uint8_t *)"\x03\x01\x02", 3, &cs) == OHACP_OK && cs.sco_codec == OHACP_SCO_MSBC);
    CHECK(ohacp_recording_state_read((const uint8_t *)"\x07\x00\x00\x00\x02\x01\x01", 7, &rs) == OHACP_OK);
    CHECK(rs.recording_id == 7 && rs.state == OHACP_RECSTATE_CAPTURING && rs.reason == OHACP_RECREASON_CALL_START);
    CHECK(ohacp_buffer_state_read((const uint8_t *)"\x4b\x00\x10\x00\x00\x01", 6, &bs) == OHACP_OK);
    CHECK(bs.level == 75 && bs.pending_bytes == 4096 && bs.flags == 1);
    CHECK(ohacp_buffer_state_read(buf, 5, &bs) == OHACP_E_MALFORMED);
}

static void test_ack(void)
{
    uint8_t buf[96];
    ohacp_ack_commit_t a, b;
    ohacp_wr_t w;
    size_t n;

    /* Body of the ACK_COMMIT in spec vector V5. */
    n = ohacp_test_hex("07 00 00 00 02 00 f4 01 00 00 01 f2 01 00 00", buf, sizeof buf);
    CHECK(ohacp_ack_commit_read(buf, n, &a) == OHACP_OK);
    CHECK(a.recording_id == 7 && a.count == 2 && a.next_seq[0] == 500 && a.track[1] == 1 && a.next_seq[1] == 498);
    CHECK(a.nranges == 0);

    a.nranges = 2;
    a.ranges[0].track = 0;
    a.ranges[0].from = 600;
    a.ranges[0].to = 700;
    a.ranges[1].track = 1;
    a.ranges[1].from = 510;
    a.ranges[1].to = 520;
    ohacp_wr_init(&w, buf, sizeof buf);
    ohacp_ack_commit_write(&w, &a);
    CHECK(w.err == 0 && w.pos == 15 + 2 * 11);
    CHECK(ohacp_ack_commit_read(buf, w.pos, &b) == OHACP_OK && b.nranges == 2 && b.ranges[1].to == 520);
    buf[15 + 2 + 5] = 0; /* range "to" of first range below "from" */
    buf[15 + 2 + 6] = 0;
    CHECK(ohacp_ack_commit_read(buf, w.pos, &b) == OHACP_E_MALFORMED);
    CHECK(ohacp_ack_commit_read(buf, 4, &b) == OHACP_E_MALFORMED);
}

int main(void)
{
    test_session();
    test_codes();
    test_recording();
    test_ack();
    return ohacp_test_report("messages");
}
