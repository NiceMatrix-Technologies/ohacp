/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Stream configurations (spec 4.3, 5.1, ADR-0008): track layout, and which of the client's
 * preferences the earphone can record now (capabilities, call codec, link budget). */
#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_budget.h"
#include "ohacp/ohacp_registry.h"

uint8_t ohacp_dev_layout_tracks(uint8_t layout)
{
    switch (layout) {
    case OHACP_LAYOUT_DUAL:
    case OHACP_LAYOUT_ANC_MEASURE: return 2;
    case OHACP_LAYOUT_UPLINK:
    case OHACP_LAYOUT_DOWNLINK:
    case OHACP_LAYOUT_MIX: return 1;
    default: return 0;
    }
}

uint8_t ohacp_dev_track_source(uint8_t layout, uint8_t track)
{
    switch (layout) {
    case OHACP_LAYOUT_DUAL: return track == 0u ? OHACP_SOURCE_UPLINK : OHACP_SOURCE_DOWNLINK;
    case OHACP_LAYOUT_UPLINK: return OHACP_SOURCE_UPLINK;
    case OHACP_LAYOUT_DOWNLINK: return OHACP_SOURCE_DOWNLINK;
    case OHACP_LAYOUT_ANC_MEASURE: return track == 0u ? OHACP_SOURCE_REF_MIC : OHACP_SOURCE_ERR_MIC;
    default: return OHACP_SOURCE_MIX;
    }
}

static int layout_allowed(uint32_t f, uint8_t layout)
{
    switch (layout) {
    case OHACP_LAYOUT_DUAL: return (f & OHACP_FEAT_CALL_DUAL) != 0u;
    case OHACP_LAYOUT_UPLINK: return (f & OHACP_FEAT_CALL_UPLINK) != 0u;
    case OHACP_LAYOUT_DOWNLINK: return (f & OHACP_FEAT_CALL_DOWNLINK) != 0u;
    case OHACP_LAYOUT_MIX: return (f & OHACP_FEAT_CALL_MIX) != 0u;
    default: return 0; /* AMBIENT: not in this firmware yet; ANC_MEASURE: only by its own request */
    }
}

int ohacp_dev_codec_variable(uint8_t codec)
{
    return codec == OHACP_CODEC_OPUS || codec == OHACP_CODEC_SPEEX;
}

int ohacp_dev_cfg_feasible(const ohacp_dev_t *d, const ohacp_stream_config_t *c, int need_call)
{
    const ohacp_caps_t *caps = d->cfg.caps;
    ohacp_cost_t cost;
    uint16_t fb = ohacp_frame_bytes(c);
    if (fb == 0u || c->codec == OHACP_CODEC_LC3 || !ohacp_caps_supports(caps, c) ||
        (!OHACP_CFG_PCM_INPUT && (c->codec == OHACP_CODEC_IMA_ADPCM || c->codec == OHACP_CODEC_PCM)) ||
        !layout_allowed(d->cfg.features, c->layout) ||
        fb > OHACP_CFG_ENC_FRAME_MAX + (ohacp_dev_codec_variable(c->codec) ? 1u : 0u) ||
        3u + (uint32_t)fb > OHACP_CFG_LIVE_MSG_MAX) {
        return 0;
    }
    if (need_call && ((c->codec == OHACP_CODEC_MSBC && d->call.sco_codec != OHACP_SCO_MSBC) ||
                      (c->codec == OHACP_CODEC_CVSD && d->call.sco_codec != OHACP_SCO_CVSD))) {
        return 0; /* passthrough needs the matching call codec */
    }
    if (caps->has_link_budget && caps->call_kbps != 0u &&
        (ohacp_stream_cost(c, d->att_mtu < 23u ? 23u : d->att_mtu, &cost) != 0 ||
         !ohacp_cost_within(cost.att_bps, caps->call_kbps, 100u))) {
        return 0;
    }
    return 1;
}

int ohacp_dev_pick_pref(const ohacp_dev_t *d, uint8_t from, int need_call)
{
    uint8_t i;
    for (i = from; i < d->rec.npref; i++) {
        if (ohacp_dev_cfg_feasible(d, &d->rec.prefs[i], need_call)) {
            return i;
        }
    }
    return -1;
}

