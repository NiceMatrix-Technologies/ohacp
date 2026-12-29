/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Link cost (spec 2.9): every row of the throughput budget table, frame sizes, limits. */
#include "ohacp/ohacp_budget.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"
#include "ohacp_test.h"

#define CFG(layout, codec, rate, dur, kbps) \
    { OHACP_LAYOUT_##layout, OHACP_CODEC_##codec, OHACP_RATE_##rate, OHACP_DUR_##dur, (kbps) }

typedef struct {
    ohacp_stream_config_t cfg;
    uint32_t dk23, pps23, dk247, pps247; /* spec 2.9: kbps x10 and packets per second */
} row_t;

/* Spec 2.9 table, MTU 23 and MTU 247 columns. */
static const row_t table[] = {
    {CFG(DUAL, MSBC, 16000, 7_5MS, 0), 1287, 821, 1227, 83},
    {CFG(DUAL, CVSD, 8000, 7_5MS, 0), 1354, 862, 1291, 83},
    {CFG(DUAL, IMA_ADPCM, 16000, 20MS, 0), 1387, 880, 1323, 80},
    {CFG(MIX, IMA_ADPCM, 16000, 20MS, 0), 694, 440, 662, 40},
    {CFG(DUAL, IMA_ADPCM, 8000, 20MS, 0), 714, 460, 680, 40},
    {CFG(MIX, IMA_ADPCM, 8000, 20MS, 0), 357, 230, 340, 20},
    {CFG(DUAL, OPUS, 16000, 20MS, 16), 350, 220, 334, 20},
    {CFG(DUAL, OPUS, 16000, 20MS, 12), 267, 180, 254, 20},
};

/* kbps x10 rounded to nearest, as printed in the spec. */
static uint32_t dk(uint32_t bps)
{
    return (bps + 50u) / 100u;
}

int main(void)
{
    ohacp_cost_t c;
    unsigned i;
    ohacp_stream_config_t x;

    for (i = 0; i < sizeof table / sizeof table[0]; i++) {
        CHECK(ohacp_stream_cost(&table[i].cfg, 23, &c) == OHACP_OK);
        CHECK(dk(c.att_bps) == table[i].dk23 || dk(c.att_bps) == table[i].dk23 + 1u);
        CHECK(c.pkts_per_s == table[i].pps23);
        CHECK(ohacp_stream_cost(&table[i].cfg, 247, &c) == OHACP_OK);
        CHECK(dk(c.att_bps) == table[i].dk247 || dk(c.att_bps) == table[i].dk247 + 1u);
        CHECK(c.pkts_per_s == table[i].pps247);
    }

    /* mSBC dual in detail: 13 frames per message, 744 bytes, 4 packets at MTU 247. */
    CHECK(ohacp_stream_cost(&table[0].cfg, 247, &c) == OHACP_OK);
    CHECK(c.frame_bytes == 57 && c.frames_per_msg == 13 && c.msg_bytes == 744 && c.tracks == 2);

    /* Frame sizes. */
    x = (ohacp_stream_config_t)CFG(MIX, IMA_ADPCM, 16000, 20MS, 0);
    CHECK(ohacp_frame_bytes(&x) == 164);
    x = (ohacp_stream_config_t)CFG(MIX, PCM, 16000, 10MS, 0);
    CHECK(ohacp_frame_bytes(&x) == 320);
    x = (ohacp_stream_config_t)CFG(MIX, OPUS, 16000, 20MS, 0); /* variable codec needs kbps */
    CHECK(ohacp_frame_bytes(&x) == 0);
    x = (ohacp_stream_config_t)CFG(MIX, MSBC, 8000, 7_5MS, 0); /* mSBC is 16 kHz only */
    CHECK(ohacp_frame_bytes(&x) == 0);
    x = (ohacp_stream_config_t)CFG(MIX, LC3, 16000, 10MS, 0);
    CHECK(ohacp_frame_bytes(&x) == 0);
    x = (ohacp_stream_config_t)CFG(MIX, IMA_ADPCM, 16000, 7_5MS, 0); /* not an ADPCM duration */
    CHECK(ohacp_frame_bytes(&x) == 0);
    x = (ohacp_stream_config_t)CFG(MIX, IMA_ADPCM, 16000, 10MS, 0);
    CHECK(ohacp_frame_bytes(&x) == 84);
    x = (ohacp_stream_config_t)CFG(MIX, SPEEX, 16000, 10MS, 16); /* Speex is 20 ms only */
    CHECK(ohacp_frame_bytes(&x) == 0);
    x = (ohacp_stream_config_t)CFG(MIX, OPUS, 32000, 20MS, 16); /* 32 kHz is not an Opus rate */
    CHECK(ohacp_frame_bytes(&x) == 0);
    x = (ohacp_stream_config_t)CFG(MIX, CVSD, 8000, 10MS, 0); /* 64 kbit/s */
    CHECK(ohacp_frame_bytes(&x) == 80);
    x = (ohacp_stream_config_t)CFG(MIX, CVSD, 16000, 10MS, 0);
    CHECK(ohacp_frame_bytes(&x) == 0);

    /* Message size cap: PCM 16 kHz 20 ms (640-byte frames) packs one frame per message. */
    x = (ohacp_stream_config_t)CFG(MIX, PCM, 16000, 20MS, 0);
    CHECK(ohacp_stream_cost(&x, 247, &c) == OHACP_OK && c.frames_per_msg == 1);
    /* PCM 48 kHz 20 ms (1920 bytes) does not fit in a message. */
    x = (ohacp_stream_config_t)CFG(MIX, PCM, 48000, 20MS, 0);
    CHECK(ohacp_stream_cost(&x, 247, &c) == OHACP_E_RANGE);
    /* 60 ms frames: one frame per message. */
    x = (ohacp_stream_config_t)CFG(MIX, IMA_ADPCM, 8000, 60MS, 0);
    CHECK(ohacp_stream_cost(&x, 247, &c) == OHACP_OK && c.frames_per_msg == 1);
    /* MTU below 23 is invalid. */
    CHECK(ohacp_stream_cost(&table[0].cfg, 22, &c) == OHACP_E_RANGE);

    /* Budget check. */
    CHECK(ohacp_cost_within(50000u, 100u, 50u) == 1);
    CHECK(ohacp_cost_within(50001u, 100u, 50u) == 0);
    CHECK(ohacp_cost_within(1u, 0u, 80u) == 0);

    return ohacp_test_report("proto_budget");
}
