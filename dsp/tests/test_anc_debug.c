/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Measurement sweep and parameter block against spec/vectors/04-anc-debug.md, and their limits. */
#include <string.h>

#include "ohacp/ohacp_anc_block.h"
#include "ohacp/ohacp_crypto.h"
#include "ohacp/ohacp_msg_notice.h" /* ohacp_crc32 */
#include "ohacp/ohacp_sweep.h"
#include "ohacp_test.h"

static uint8_t raw[2u * 52800u];

static size_t render(const ohacp_sweep_params_t *p, uint32_t rate, uint32_t n)
{
    ohacp_sweep_t s;
    uint32_t i;
    ohacp_sweep_init(&s, p, rate);
    for (i = 0; i < n; i++) {
        uint16_t v = (uint16_t)ohacp_sweep_next(&s);
        raw[2u * i] = (uint8_t)v;
        raw[2u * i + 1u] = (uint8_t)(v >> 8);
    }
    return 2u * (size_t)n;
}

static int16_t at(uint32_t i)
{
    return (int16_t)(uint16_t)(raw[2u * i] | (uint16_t)(raw[2u * i + 1u] << 8));
}

static void vectors_sweep(void)
{
    static const ohacp_sweep_params_t a = {20, 8000, 618095, 1000, 100}, b = {100, 20000, 11404468, 100, 20};
    static const int16_t a0[8] = {0, 0, 0, 0, 0, 1, 1, 2}, b0[8] = {0, 4, 19, 44, 78, 122, 176, 239};
    static const int16_t a1[8] = {-79, 21, 25, -50, 48, -32, 10, 0}, b1[8] = {250, 130, -370, 442, -375, 230, -85, 0};
    uint8_t want[16];
    size_t n;
    uint32_t i;
    CHECK(ohacp_crc32(0, raw, render(&a, 48000, 52800)) == 0xF050E9DEu);
    n = ohacp_test_hex("0b e8 77 e6 10 e5 d8 e3 d2 e2 ff e1 60 e1 f7 e0", want, sizeof want);
    CHECK_MEM(raw + 2 * 24000, n, want, n);
    for (i = 0; i < 8u; i++) {
        CHECK(at(i) == a0[i] && at(47992u + i) == a1[i] && at(48000u + i) == 0);
    }
    CHECK(ohacp_crc32(0, raw, render(&b, 16000, 1920)) == 0xFB75E3B7u);
    n = ohacp_test_hex("59 4c f6 42 67 32 64 1c 41 03 b3 e9 84 d2 42 c0", want, sizeof want);
    CHECK_MEM(raw + 2 * 800, n, want, n);
    for (i = 0; i < 8u; i++) {
        CHECK(at(i) == b0[i] && at(1592u + i) == b1[i]);
    }
}

/* Every sweep is the same; without a pause they follow each other directly. */
static void repeats(void)
{
    ohacp_sweep_params_t p = {100, 20000, 11404468, 100, 20};
    render(&p, 16000, 3u * 1920u);
    CHECK_MEM(raw, 3840, raw + 3840, 3840);
    CHECK_MEM(raw, 3840, raw + 7680, 3840);
    p.pause_ms = 0;
    render(&p, 16000, 3200);
    CHECK_MEM(raw, 3200, raw + 3200, 3200);
}

/* The largest values stay within the amplitude, also when the frequency reaches half the rate. */
static void limits(void)
{
    static const ohacp_sweep_params_t steep = {1, 32767, 0xFFFFFFFFu, 1000, 0}, high = {23999, 32767, 0, 1000, 0},
                                      tone = {1000, 1, 0, 100, 0};
    uint32_t i;
    int peak = 0;
    render(&steep, 48000, 48000);
    for (i = 0; i < 48000u; i++) {
        peak = at(i) > peak ? at(i) : at(i) < -peak ? -at(i) : peak;
    }
    CHECK(peak <= 32767);
    render(&high, 48000, 48000);
    peak = 0;
    for (i = 0; i < 48000u; i++) {
        peak = at(i) > peak ? at(i) : at(i) < -peak ? -at(i) : peak;
    }
    CHECK(peak > 32000 && peak <= 32767);
    render(&tone, 48000, 4800);
    for (i = 0; i < 4800u; i++) {
        CHECK(at(i) >= -1 && at(i) <= 1);
    }
}

static void block(void)
{
    static const ohacp_biquad_t ff = {268435456, -134217728, 0, -429496730, 0},
                                fb = {53687091, 0, -53687091, -858993459, 429496730};
    const ohacp_anc_block_hdr_t h = {7, 1, 2};
    ohacp_anc_block_hdr_t h2;
    ohacp_anc_params_t p, q;
    uint8_t out[OHACP_ANC_BLOCK_MAX], want[64], key[16], mac[16];
    ohacp_aes128_t aes;
    ohacp_cmac_t c;
    size_t n, i;
    memset(&p, 0, sizeof p);
    p.nff = 1;
    p.nfb = 1;
    p.ff[0] = ff;
    p.fb[0] = fb;
    p.out_limit = 16422;
    p.ff_gain = 32767;
    p.fb_gain = 16384;
    n = ohacp_anc_block_write(&h, &p, out);
    CHECK_MEM(out, n, want,
              ohacp_test_hex("07 00 00 00 01 02 26 40 ff 7f 00 40 01 01 00 00 00 00 00 10 00 00 00 f8 00 00 00 00 "
                             "66 66 66 e6 00 00 00 00 33 33 33 03 00 00 00 00 cd cc cc fc cd cc cc cc 9a 99 99 19",
                             want, sizeof want));
    ohacp_test_hex("10 11 12 13 14 15 16 17 18 19 1a 1b 1c 1d 1e 1f", key, sizeof key);
    ohacp_aes128_init(&aes, key);
    ohacp_cmac_init(&c, &aes);
    ohacp_cmac_update(&c, out, n);
    ohacp_cmac_final(&c, mac);
    CHECK_MEM(mac, 16, want, ohacp_test_hex("5d ef 68 7f 07 5f 6f 6b 94 0a 6e 95 b9 d1 70 62", want, sizeof want));
    CHECK(ohacp_anc_block_read(out, n, &h2, &q) == 0);
    CHECK(h2.design == 7u && h2.listen == 1u && h2.level == 2u);
    CHECK(q.nff == 1u && q.nfb == 1u && q.nmus == 0u && q.out_limit == 16422 && q.ff_gain == 32767 && q.fb_gain == 16384);
    CHECK_MEM(&q.ff[0], sizeof ff, &ff, sizeof ff);
    CHECK_MEM(&q.fb[0], sizeof fb, &fb, sizeof fb);
    for (i = 0; i < n; i++) { /* every other length is refused */
        CHECK(ohacp_anc_block_read(out, i, &h2, &q) == -1);
    }
    out[15] = 1; /* reserved: ignored (spec 1.4) */
    CHECK(ohacp_anc_block_read(out, n, &h2, &q) == 0);
    out[15] = 0;
    for (i = 12; i < 15u; i++) { /* counts that do not fit the length */
        uint8_t was = out[i];
        out[i] = (uint8_t)(was + 1u);
        CHECK(ohacp_anc_block_read(out, n, &h2, &q) == -1);
        out[i] = 7;
        CHECK(ohacp_anc_block_read(out, n, &h2, &q) == -1);
        out[i] = was;
    }
    p.nff = p.nfb = p.nmus = OHACP_ANC_BIQUADS;
    for (i = 0; i < OHACP_ANC_BIQUADS; i++) {
        p.mus[i] = ff;
        p.mus[i].b2 = (int32_t)i - 3;
    }
    n = ohacp_anc_block_write(&h, &p, out);
    CHECK(n == OHACP_ANC_BLOCK_MAX && n == 376u);
    CHECK(ohacp_anc_block_read(out, n, &h2, &q) == 0);
    CHECK_MEM(q.mus, sizeof q.mus, p.mus, sizeof p.mus);
    CHECK_MEM(q.fb, sizeof q.fb, p.fb, sizeof p.fb);
    p.nmus = OHACP_ANC_BIQUADS + 1u;
    CHECK(ohacp_anc_block_write(&h, &p, out) == 0u);
}

int main(void)
{
    vectors_sweep();
    repeats();
    limits();
    block();
    return ohacp_test_report("anc_debug");
}
