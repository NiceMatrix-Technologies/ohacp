/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Builds the spec test vectors (spec/vectors/) with this library and compares byte by byte.
 * tools/ci/check_vector_sync.py checks that every hex string of the spec appears in proto/tests.
 */
#include <string.h>

#include "ohacp/ohacp_audio.h"
#include "ohacp/ohacp_auth.h"
#include "ohacp/ohacp_control.h"
#include "ohacp/ohacp_link.h"
#include "ohacp/ohacp_msg_storage.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"
#include "ohacp/ohacp_tlv.h"
#include "ohacp_test.h"

static uint8_t K[16], DEV[8], NC[8], ND[8], SK[16];

static void v1_v2_hello(void)
{
    uint8_t out[64], want[64];
    ohacp_wr_t w;
    ohacp_wr_init(&w, out, sizeof out);
    ohacp_req_write_hdr(&w, OHACP_OP_HELLO, 0, 0x1234);
    ohacp_wr_u8(&w, 1);
    ohacp_wr_u8(&w, 1);
    ohacp_wr_u8(&w, 0);
    ohacp_wr_u16(&w, 4096);
    ohacp_tlv_put(&w, OHACP_TLV_CLIENT_NAME, 0, "NiceRecorder-Example", 20);
    CHECK_MEM(out, w.pos, want,
              ohacp_test_hex("01 00 34 12 01 01 00 00 10 01 14 4e 69 63 65 52 65 63 6f 72 64 65 72 2d 45 78 61 6d 70 6c 65",
                             want, sizeof want));

    ohacp_wr_init(&w, out, sizeof out);
    ohacp_rsp_write_hdr(&w, OHACP_OP_HELLO, 0, 0x1234, OHACP_ST_OK);
    ohacp_wr_u8(&w, 1);
    ohacp_wr_u8(&w, 0);
    ohacp_wr_u16(&w, 128);
    ohacp_wr_u16(&w, 244);
    ohacp_wr_u8(&w, 1);
    ohacp_wr_u8(&w, 2);
    ohacp_wr_u32(&w, OHACP_FEAT_CALL_UPLINK | OHACP_FEAT_CALL_DOWNLINK | OHACP_FEAT_CALL_DUAL |
                        OHACP_FEAT_CALL_MIX | OHACP_FEAT_TIME_ANCHOR);
    CHECK_MEM(out, w.pos, want, ohacp_test_hex("01 00 34 12 00 01 00 80 00 f4 00 01 02 0f 01 00 00", want, sizeof want));
    {
        uint8_t pkt[32];
        ohacp_frag_t f;
        size_t n;
        size_t msg_len = w.pos;
        ohacp_frag_init(&f, OHACP_CH_CONTROL, out, msg_len);
        n = ohacp_frag_next(&f, 0, pkt, 244);
        CHECK_MEM(pkt, n, want, ohacp_test_hex("c0 01 00 34 12 00 01 00 80 00 f4 00 01 02 0f 01 00 00", want, sizeof want));
    }
}

static void v4_auth(void)
{
    uint8_t ctx[25], mac_d[8], mac_c[8], out[32], want[32];
    ohacp_wr_t w;
    ohacp_auth_ctx(ctx, 1, NC, ND, DEV);
    CHECK_MEM(ctx, 25, want, ohacp_test_hex("01 c0 c1 c2 c3 c4 c5 c6 c7 d0 d1 d2 d3 d4 d5 d6 d7 a1 a2 a3 a4 a5 a6 a7 a8", want, sizeof want));
    ohacp_auth_derive(K, ctx, mac_d, mac_c, SK);
    CHECK_MEM(mac_d, 8, want, ohacp_test_hex("9e 22 63 ca 39 9e 99 1b", want, sizeof want));
    CHECK_MEM(mac_c, 8, want, ohacp_test_hex("2a 34 77 cd 0b dd b9 1d", want, sizeof want));
    CHECK_MEM(SK, 16, want, ohacp_test_hex("25 dc 85 2d b2 fe fc 9e 8a 22 64 44 68 45 12 c7", want, sizeof want));

    ohacp_wr_init(&w, out, sizeof out);
    ohacp_req_write_hdr(&w, OHACP_OP_AUTH_CHALLENGE, 0, 0x0100);
    ohacp_wr_u8(&w, 1);
    ohacp_wr_bytes(&w, NC, 8);
    CHECK_MEM(out, w.pos, want, ohacp_test_hex("11 00 00 01 01 c0 c1 c2 c3 c4 c5 c6 c7", want, sizeof want));

    ohacp_wr_init(&w, out, sizeof out);
    ohacp_rsp_write_hdr(&w, OHACP_OP_AUTH_CHALLENGE, 0, 0x0100, OHACP_ST_OK);
    ohacp_wr_bytes(&w, ND, 8);
    ohacp_wr_bytes(&w, mac_d, 8);
    CHECK_MEM(out, w.pos, want, ohacp_test_hex("11 00 00 01 00 d0 d1 d2 d3 d4 d5 d6 d7 9e 22 63 ca 39 9e 99 1b", want, sizeof want));

    ohacp_wr_init(&w, out, sizeof out);
    ohacp_req_write_hdr(&w, OHACP_OP_AUTH_PROVE, 0, 0x0101);
    ohacp_wr_u8(&w, 1);
    ohacp_wr_bytes(&w, mac_c, 8);
    CHECK_MEM(out, w.pos, want, ohacp_test_hex("12 00 01 01 01 2a 34 77 cd 0b dd b9 1d", want, sizeof want));

    ohacp_wr_init(&w, out, sizeof out);
    ohacp_rsp_write_hdr(&w, OHACP_OP_AUTH_PROVE, 0, 0x0101, OHACP_ST_OK);
    ohacp_wr_u8(&w, 1);
    ohacp_wr_u8(&w, OHACP_PERM_RECORD | OHACP_PERM_STORAGE | OHACP_PERM_CONFIGURE);
    CHECK_MEM(out, w.pos, want, ohacp_test_hex("12 00 01 01 00 01 07", want, sizeof want));
}

static void v5_request_tags(void)
{
    ohacp_aes128_t sk;
    uint8_t out[32], want[32];
    uint32_t last = 0;
    ohacp_wr_t w;
    ohacp_aes128_init(&sk, SK);

    ohacp_wr_init(&w, out, sizeof out);
    ohacp_req_write_hdr(&w, OHACP_OP_STOP_RECORDING, 1, 1);
    ohacp_wr_u32(&w, 7);
    ohacp_req_tag(&sk, 1, out, w.pos, out + w.pos);
    CHECK_MEM(out, w.pos + 4, want, ohacp_test_hex("21 01 01 00 07 00 00 00 38 68 6c d3", want, sizeof want));
    CHECK(ohacp_req_verify(&sk, &last, out, w.pos + 4) == OHACP_OK && last == 1);
    CHECK(ohacp_req_verify(&sk, &last, out, w.pos + 4) == OHACP_E_AUTH); /* replay */

    ohacp_wr_init(&w, out, sizeof out);
    ohacp_req_write_hdr(&w, OHACP_OP_ACK_COMMIT, 1, 2);
    ohacp_wr_u32(&w, 7);
    ohacp_wr_u8(&w, 2);
    ohacp_wr_u8(&w, 0);
    ohacp_wr_u32(&w, 500);
    ohacp_wr_u8(&w, 1);
    ohacp_wr_u32(&w, 498);
    ohacp_req_tag(&sk, 2, out, w.pos, out + w.pos);
    CHECK_MEM(out, w.pos + 4, want,
              ohacp_test_hex("30 01 02 00 07 00 00 00 02 00 f4 01 00 00 01 f2 01 00 00 af db 9e bd", want, sizeof want));
    out[5] ^= 1u; /* tampered body */
    CHECK(ohacp_req_verify(&sk, &last, out, w.pos + 4) == OHACP_E_AUTH && last == 1);
    out[5] ^= 1u;
    CHECK(ohacp_req_verify(&sk, &last, out, w.pos + 4) == OHACP_OK && last == 2);
}

static void v6_audio(void)
{
    static const char *const msg_hex =
        "11 05 00 e7 a7 42 24 12 73 ab d4 ed 04 1f 55 ef 6b 30 ba e7 a5 36 07 d8 b8 53 5b c1 28 c9 79 1c 63 94 54 3d 7e f7 3e 56 00 73 8e 41 02 f6 11 c2 9c dc 78 c7 2e 89 4c e9 e4 54 ba 0c 66 b4 7b 6d 98 e5 fd 9a 0e 62 f7 e7 79 6b 3c 20 62 93 69 6b ae cb ff 91 ca 4f 43 b8 a6 da 38 8f f4 cc 88 65 f9 fc f2 ee bc d6 c9 ba bf 63 d4 32 14 06 4f d3 98 94 3f a0 d2";
    static const char *const mtu23[7] = {
        "99 11 05 00 e7 a7 42 24 12 73 ab d4 ed 04 1f 55 ef 6b 30 ba",
        "1a e7 a5 36 07 d8 b8 53 5b c1 28 c9 79 1c 63 94 54 3d 7e f7",
        "1b 3e 56 00 73 8e 41 02 f6 11 c2 9c dc 78 c7 2e 89 4c e9 e4",
        "1c 54 ba 0c 66 b4 7b 6d 98 e5 fd 9a 0e 62 f7 e7 79 6b 3c 20",
        "1d 62 93 69 6b ae cb ff 91 ca 4f 43 b8 a6 da 38 8f f4 cc 88",
        "1e 65 f9 fc f2 ee bc d6 c9 ba bf 63 d4 32 14 06 4f d3 98 94",
        "5f 3f a0 d2"};
    ohacp_aes128_t sk;
    uint8_t f1[57], f2[57], out[160], want[160], pkt[20], plain[57];
    ohacp_wr_t w;
    ohacp_frag_t fr;
    ohacp_audio_msg_t m;
    ohacp_frame_iter_t it;
    const uint8_t *frame;
    size_t i, n, flen;

    ohacp_aes128_init(&sk, SK);
    f1[0] = 0xAD;
    f2[0] = 0xAD;
    for (i = 0; i < 56; i++) {
        f1[i + 1] = (uint8_t)(i * 3u);
        f2[i + 1] = (uint8_t)(i * 5u + 1u);
    }
    memcpy(plain, f1, sizeof plain);
    CHECK_MEM(f1, 57, want, ohacp_test_hex("ad 00 03 06 09 0c 0f 12 15 18 1b 1e 21 24 27 2a 2d 30 33 36 39 3c 3f 42 45 48 4b 4e 51 54 57 5a 5d 60 63 66 69 6c 6f 72 75 78 7b 7e 81 84 87 8a 8d 90 93 96 99 9c 9f a2 a5", want, sizeof want));
    CHECK_MEM(f2, 57, want, ohacp_test_hex("ad 01 06 0b 10 15 1a 1f 24 29 2e 33 38 3d 42 47 4c 51 56 5b 60 65 6a 6f 74 79 7e 83 88 8d 92 97 9c a1 a6 ab b0 b5 ba bf c4 c9 ce d3 d8 dd e2 e7 ec f1 f6 fb 00 05 0a 0f 14", want, sizeof want));
    {
        /* Keystream block 0 of frame 1 equals AES(SK, counter block 0) from the spec. */
        uint8_t zero[16], ctr[16], ks[16];
        memset(zero, 0, sizeof zero);
        ohacp_audio_crypt(&sk, 7, 1, 0x00010005u, zero, sizeof zero);
        ohacp_test_hex("07 00 00 00 01 01 05 00 01 00 00 00 00 00 00 00", ctr, sizeof ctr);
        ohacp_aes128_encrypt(&sk, ctr, ks);
        CHECK_MEM(zero, 16, ks, 16);
    }
    ohacp_audio_crypt(&sk, 7, 1, 0x00010005u, f1, sizeof f1);
    ohacp_audio_crypt(&sk, 7, 1, 0x00010006u, f2, sizeof f2);
    ohacp_wr_init(&w, out, sizeof out);
    ohacp_audio_write_live_hdr(&w, OHACP_KIND_FRAMES, 1, 1, 0x0005);
    ohacp_wr_bytes(&w, f1, sizeof f1);
    ohacp_wr_bytes(&w, f2, sizeof f2);
    CHECK_MEM(out, w.pos, want, ohacp_test_hex(msg_hex, want, sizeof want));

    ohacp_frag_init(&fr, OHACP_CH_LIVE, out, w.pos);
    for (i = 0; i < 7; i++) {
        n = ohacp_frag_next(&fr, (uint8_t)((9u + i) & 0xFu), pkt, 20);
        CHECK_MEM(pkt, n, want, ohacp_test_hex(mtu23[i], want, sizeof want));
    }
    CHECK(ohacp_frag_next(&fr, 0, pkt, 20) == 0);
    {
        uint8_t big[244];
        ohacp_frag_init(&fr, OHACP_CH_LIVE, out, w.pos);
        n = ohacp_frag_next(&fr, 9, big, sizeof big);
        CHECK_MEM(big, n, want, ohacp_test_hex("d9 11 05 00 e7 a7 42 24 12 73 ab d4 ed 04 1f 55 ef 6b 30 ba e7 a5 36 07 d8 b8 53 5b c1 28 c9 79 1c 63 94 54 3d 7e f7 3e 56 00 73 8e 41 02 f6 11 c2 9c dc 78 c7 2e 89 4c e9 e4 54 ba 0c 66 b4 7b 6d 98 e5 fd 9a 0e 62 f7 e7 79 6b 3c 20 62 93 69 6b ae cb ff 91 ca 4f 43 b8 a6 da 38 8f f4 cc 88 65 f9 fc f2 ee bc d6 c9 ba bf 63 d4 32 14 06 4f d3 98 94 3f a0 d2", want, sizeof want));
    }

    /* Receiver side: parse, iterate, restore the sequence number, decrypt. */
    CHECK(ohacp_audio_parse_live(out, w.pos, &m) == OHACP_OK);
    ohacp_frame_iter_init(&it, &m, 57);
    CHECK(ohacp_frame_next(&it, &frame, &flen) == 1 && flen == 57);
    memcpy(f1, frame, flen);
    ohacp_audio_crypt(&sk, 7, 1, ohacp_seq_extend(0x00010000u, (uint16_t)m.seq), f1, flen);
    CHECK_MEM(f1, 57, plain, 57);
}

static void v10_call_number(void)
{
    static const char plain[] = "+17805550123*45#678";
    uint8_t want[64], out[64];
    ohacp_call_number_t n;
    ohacp_aes128_t sk;
    ohacp_wr_t w;
    ohacp_test_hex("25 dc 85 2d b2 fe fc 9e 8a 22 64 44 68 45 12 c7", want, sizeof want);
    ohacp_aes128_init(&sk, want);
    n.direction = OHACP_CALLDIR_INCOMING;
    n.len = (uint8_t)(sizeof plain - 1u);
    memcpy(n.number, plain, n.len);
    CHECK(ohacp_call_number_valid(n.number, n.len));
    ohacp_number_crypt(&sk, 7, n.number, n.len);
    CHECK_MEM(n.number, n.len, want, ohacp_test_hex(
        "c9 2a 48 1a ab 58 ba cd a1 ca 98 83 88 88 22 33 a9 25 9c", want, sizeof want));
    {
        /* The first 16 bytes are the number XOR AES(SK, counter block 0). */
        uint8_t ctr[16], ks[16];
        size_t i;
        ohacp_test_hex("07 00 00 00 00 02 00 00 00 00 00 00 00 00 00 00", ctr, sizeof ctr);
        ohacp_aes128_encrypt(&sk, ctr, ks);
        for (i = 0; i < sizeof ks; i++) {
            ks[i] ^= (uint8_t)plain[i];
        }
        CHECK_MEM(ks, sizeof ks, n.number, sizeof ks);
    }
    ohacp_wr_init(&w, out, sizeof out);
    ohacp_evt_write_hdr(&w, OHACP_EV_CALL_NUMBER, 1);
    ohacp_wr_u32(&w, 7);
    ohacp_call_number_write(&w, &n);
    CHECK_MEM(out, w.pos, want, ohacp_test_hex(
        "8c 01 07 00 00 00 01 c9 2a 48 1a ab 58 ba cd a1 ca 98 83 88 88 22 33 a9 25 9c", want, sizeof want));
    CHECK(ohacp_call_number_read(out + 6, w.pos - 6u, &n) == OHACP_OK && n.direction == OHACP_CALLDIR_INCOMING);
    ohacp_number_crypt(&sk, 7, n.number, n.len);
    CHECK(n.len == sizeof plain - 1u && memcmp(n.number, plain, n.len) == 0);
}

int main(void)
{
    ohacp_test_hex("00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0f", K, sizeof K);
    ohacp_test_hex("a1 a2 a3 a4 a5 a6 a7 a8", DEV, sizeof DEV);
    ohacp_test_hex("c0 c1 c2 c3 c4 c5 c6 c7", NC, sizeof NC);
    ohacp_test_hex("d0 d1 d2 d3 d4 d5 d6 d7", ND, sizeof ND);
    v1_v2_hello();
    v4_auth();
    v5_request_tags();
    v6_audio();
    v10_call_number();
    return ohacp_test_report("vectors");
}
