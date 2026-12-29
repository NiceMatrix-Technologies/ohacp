/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Audio messages, frame iteration and sequence restoration (spec 4.5-4.7), vectors V7 and V8. */
#include "ohacp/ohacp_audio.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"
#include "ohacp_test.h"

static void test_v7(void)
{
    uint8_t out[32], want[32];
    ohacp_wr_t w;
    ohacp_audio_msg_t m;
    ohacp_position_t pos = {7, 2, 0x00012345u};
    uint16_t count = 0;
    uint64_t anchor = 0;

    ohacp_wr_init(&w, out, sizeof out);
    ohacp_audio_write_live_hdr(&w, OHACP_KIND_GAP, 0, OHACP_GAP_OVERFLOW, 0x0010);
    ohacp_wr_u16(&w, 25);
    CHECK_MEM(out, w.pos, want, ohacp_test_hex("41 10 00 19 00", want, sizeof want));
    CHECK(ohacp_audio_parse_live(out, w.pos, &m) == OHACP_OK);
    CHECK(m.kind == OHACP_KIND_GAP && m.n == OHACP_GAP_OVERFLOW && m.seq == 0x10);
    CHECK(ohacp_audio_count(&m, &count) == OHACP_OK && count == 25);

    ohacp_wr_init(&w, out, sizeof out);
    ohacp_audio_write_live_hdr(&w, OHACP_KIND_SILENCE, 1, OHACP_SILENCE_DETECTED, 0x0100);
    ohacp_wr_u16(&w, 50);
    CHECK_MEM(out, w.pos, want, ohacp_test_hex("90 00 01 32 00", want, sizeof want));

    ohacp_wr_init(&w, out, sizeof out);
    ohacp_audio_write_position(&w, 0, &pos);
    CHECK_MEM(out, w.pos, want, ohacp_test_hex("c0 45 23 07 00 00 00 02 00 45 23 01 00", want, sizeof want));
    CHECK(ohacp_audio_parse_live(out, w.pos, &m) == OHACP_OK);
    pos.seq = 0;
    CHECK(ohacp_audio_position(&m, &pos) == OHACP_OK && pos.seq == 0x00012345u && pos.segment == 2);
    out[1] = 0x46; /* seq16 no longer matches the full sequence number */
    CHECK(ohacp_audio_parse_live(out, w.pos, &m) == OHACP_OK);
    CHECK(ohacp_audio_position(&m, &pos) == OHACP_E_MALFORMED);

    ohacp_wr_init(&w, out, sizeof out);
    ohacp_audio_write_live_hdr(&w, OHACP_KIND_META, 1, OHACP_META_TIME_ANCHOR, 0x2345);
    ohacp_wr_u64(&w, 123456789012ull);
    CHECK_MEM(out, w.pos, want, ohacp_test_hex("d1 45 23 14 1a 99 be 1c 00 00 00", want, sizeof want));
    CHECK(ohacp_audio_parse_live(out, w.pos, &m) == OHACP_OK);
    CHECK(ohacp_audio_anchor(&m, &anchor) == OHACP_OK && anchor == 123456789012ull);
}

static void test_v8(void)
{
    CHECK(ohacp_seq_extend(0x00000000u, 0x0000) == 0x00000000u);
    CHECK(ohacp_seq_extend(0x0000fff0u, 0x0003) == 0x00010003u);
    CHECK(ohacp_seq_extend(0x0001fffeu, 0x0001) == 0x00020001u);
    CHECK(ohacp_seq_extend(0x00000064u, 0x9ca4) == 0x00009ca4u);
}

static void test_frames(void)
{
    uint8_t buf[32];
    ohacp_audio_msg_t m;
    ohacp_frame_iter_t it;
    const uint8_t *f;
    size_t flen;
    size_t len = ohacp_test_hex("02 07 00  02 aa bb  01 cc  00", buf, sizeof buf); /* 3 variable frames */

    CHECK(ohacp_audio_parse_live(buf, len, &m) == OHACP_OK);
    CHECK(m.kind == OHACP_KIND_FRAMES && m.n == 2 && m.seq == 7);
    ohacp_frame_iter_init(&it, &m, 0);
    CHECK(ohacp_frame_next(&it, &f, &flen) == 1 && flen == 2 && f[1] == 0xbb);
    CHECK(ohacp_frame_next(&it, &f, &flen) == 1 && flen == 1 && f[0] == 0xcc);
    CHECK(ohacp_frame_next(&it, &f, &flen) == 1 && flen == 0);
    CHECK(ohacp_frame_next(&it, &f, &flen) == 0);

    /* Fixed-size frames: 2 frames of 3 bytes, then a trailing byte is malformed. */
    len = ohacp_test_hex("01 00 00  01 02 03  04 05 06  ff", buf, sizeof buf);
    CHECK(ohacp_audio_parse_live(buf, len, &m) == OHACP_OK);
    ohacp_frame_iter_init(&it, &m, 3);
    CHECK(ohacp_frame_next(&it, &f, &flen) == 1 && f[0] == 1);
    CHECK(ohacp_frame_next(&it, &f, &flen) == 1 && f[2] == 6);
    CHECK(ohacp_frame_next(&it, &f, &flen) == OHACP_E_MALFORMED);

    /* Truncated: header says 2 frames but only one fits. */
    CHECK(ohacp_audio_parse_live(buf, 6, &m) == OHACP_OK);
    ohacp_frame_iter_init(&it, &m, 3);
    CHECK(ohacp_frame_next(&it, &f, &flen) == 1);
    CHECK(ohacp_frame_next(&it, &f, &flen) == OHACP_E_MALFORMED);
}

static void test_bulk(void)
{
    uint8_t buf[16];
    ohacp_wr_t w;
    ohacp_audio_msg_t m;
    ohacp_wr_init(&w, buf, sizeof buf);
    ohacp_audio_write_bulk_hdr(&w, OHACP_KIND_GAP, 1, OHACP_GAP_NOT_RETAINED, 4, 0x01020304u);
    ohacp_wr_u16(&w, 9);
    CHECK(ohacp_audio_parse_bulk(buf, w.pos, &m) == OHACP_OK);
    CHECK(m.handle == 4 && m.seq == 0x01020304u && m.n == OHACP_GAP_NOT_RETAINED && m.track == 1);
    buf[0] = ohacp_audio_hdr_byte(OHACP_KIND_META, 0, 0);
    CHECK(ohacp_audio_parse_bulk(buf, w.pos, &m) == OHACP_E_MALFORMED);
    CHECK(ohacp_audio_parse_live(buf, 2, &m) == OHACP_E_MALFORMED);
}

int main(void)
{
    test_v7();
    test_v8();
    test_frames();
    test_bulk();
    return ohacp_test_report("audio");
}
