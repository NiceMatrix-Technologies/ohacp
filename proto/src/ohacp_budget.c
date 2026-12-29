/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp/ohacp_budget.h"

#include "ohacp/ohacp_msg_session.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

#define LIVE_HDR_BYTES   3u  /* hdr u8 + seq16 (spec 4.6) */
#define FRAMES_PER_MSG   16u
#define VAR_FRAME_MAX    255u

#define BIT(x) (1u << (x))
#define DUR_10_TO_60 (BIT(OHACP_DUR_10MS) | BIT(OHACP_DUR_20MS) | BIT(OHACP_DUR_40MS) | BIT(OHACP_DUR_60MS))
#define RATE_8_16    (BIT(OHACP_RATE_8000) | BIT(OHACP_RATE_16000))

/* Rates and frame durations each codec allows (spec 4.3). */
static int codec_allows(uint8_t codec, uint8_t rate, uint8_t dur)
{
    uint32_t r = BIT(rate), d = BIT(dur);
    switch (codec) {
    case OHACP_CODEC_PCM:
        return (d & (BIT(OHACP_DUR_10MS) | BIT(OHACP_DUR_20MS))) != 0u;
    case OHACP_CODEC_IMA_ADPCM:
        return (r & RATE_8_16) != 0u && (d & DUR_10_TO_60) != 0u;
    case OHACP_CODEC_MSBC:
        return rate == OHACP_RATE_16000 && dur == OHACP_DUR_7_5MS;
    case OHACP_CODEC_CVSD:
        return rate == OHACP_RATE_8000 && dur <= OHACP_DUR_20MS;
    case OHACP_CODEC_OPUS:
        return rate != OHACP_RATE_32000 && (d & DUR_10_TO_60) != 0u;
    case OHACP_CODEC_SPEEX:
        return (r & RATE_8_16) != 0u && dur == OHACP_DUR_20MS;
    default:
        return 0;
    }
}

uint16_t ohacp_frame_bytes(const ohacp_stream_config_t *c)
{
    uint16_t spf = ohacp_samples_per_frame(c->rate, c->duration);
    uint32_t us = ohacp_duration_us(c->duration), payload;
    if (spf == 0u || !codec_allows(c->codec, c->rate, c->duration)) {
        return 0u;
    }
    switch (c->codec) {
    case OHACP_CODEC_PCM:
        return (uint16_t)(2u * spf);
    case OHACP_CODEC_IMA_ADPCM:
        return (uint16_t)(4u + spf / 2u);
    case OHACP_CODEC_MSBC:
        return 57u;
    case OHACP_CODEC_CVSD:
        return spf; /* 64 kbit/s: 8 CVSD bits per 8 kHz output sample */
    default: /* OPUS, SPEEX: variable size */
        if (c->kbps == 0u) {
            return 0u;
        }
        payload = ((uint32_t)c->kbps * us + 7999u) / 8000u; /* kbit/s * us / 8000 = bytes */
        return payload <= VAR_FRAME_MAX ? (uint16_t)(payload + 1u) : 0u;
    }
}

/* amount per period_us, as a per-second rate rounded up. Frame durations (and so periods) are
 * multiples of 100 us (registry), which keeps every product in 32 bits: no 64-bit division in
 * earphone firmware. amount <= 400 000. */
static uint32_t per_second(uint32_t amount, uint32_t period_us)
{
    uint32_t p = period_us / 100u;
    return (amount * 10000u + p - 1u) / p;
}

int ohacp_stream_cost(const ohacp_stream_config_t *c, uint16_t att_mtu, ohacp_cost_t *out)
{
    uint32_t us = ohacp_duration_us(c->duration), n, frag, pkts, period_us;
    uint16_t fb = ohacp_frame_bytes(c);
    if (fb == 0u || att_mtu < OHACP_ATT_MTU_MIN || LIVE_HDR_BYTES + fb > OHACP_DEV_TX_MAX) {
        return OHACP_E_RANGE;
    }
    n = OHACP_PACK_WINDOW_US / us;
    if (n == 0u) {
        n = 1u;
    }
    if (n > FRAMES_PER_MSG) {
        n = FRAMES_PER_MSG;
    }
    if (LIVE_HDR_BYTES + n * fb > OHACP_DEV_TX_MAX) {
        n = (OHACP_DEV_TX_MAX - LIVE_HDR_BYTES) / fb;
    }
    frag = (uint32_t)att_mtu - 3u - 1u; /* ATT header, link packet header */
    out->frame_bytes = fb;
    out->frames_per_msg = (uint8_t)n;
    out->msg_bytes = (uint16_t)(LIVE_HDR_BYTES + n * fb);
    out->tracks = (c->layout == OHACP_LAYOUT_DUAL) ? 2u : 1u;
    pkts = (out->msg_bytes + frag - 1u) / frag;
    period_us = n * us;
    out->att_bps = per_second((out->msg_bytes + pkts) * 8u * out->tracks, period_us);
    out->pkts_per_s = per_second(pkts * out->tracks, period_us);
    return OHACP_OK;
}

int ohacp_cost_within(uint32_t cost_bps, uint16_t budget_kbps, uint8_t pct)
{
    return (uint64_t)cost_bps * 100u <= (uint64_t)budget_kbps * 1000u * pct;
}
