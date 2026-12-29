/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* ohacp-periph as development firmware with ANC debugging (spec 3.13): the OpenANC engine on a
 * low-latency path at 48 kHz, between microphones and a speaker given by cfg.ear. */
#include "periph.h"

#include "ohacp/ohacp_registry.h"

#if OHACP_CFG_ANC_DEBUG

#define PER_MS 48u

/* Not a secret: a real project makes its own (openanc-designer key). */
const uint8_t periph_design_key[16] = {'O', 'H', 'A', 'C', 'P', ' ', 'e', 'm', 'u', 'l', 'a', 't', 'o', 'r', ' ', '1'};

/* A new earphone has no design yet: the built-in parameters do nothing. */
static const ohacp_anc_params_t nothing[3] = {{.out_limit = 1}, {.out_limit = 1}, {.out_limit = 1}};

void periph_anc_caps(periph_t *p)
{
    if (p->flash_sectors > 0u && p->cfg.spool_bytes > 0u) {
        p->caps.codecs[p->caps.ncodecs++] =
            (ohacp_codec_cap_t){OHACP_CODEC_PCM, 1u << OHACP_RATE_48000, 1u << OHACP_LAYOUT_ANC_MEASURE,
                                1u << OHACP_DUR_10MS, 0, 0, 0};
    }
}

void periph_anc_cfg(ohacp_dev_cfg_t *dc, ohacp_dev_port_t *port)
{
    dc->features |= OHACP_FEAT_ANC_DEBUG;
    dc->anc_params = nothing;
    dc->anc_count = 3;
    dc->transparency_params = nothing;
    dc->transparency_count = 2;
    dc->anc_rate_hz = PER_MS * 1000u;
    dc->anc_design_key = periph_design_key;
    port->noise_apply = NULL; /* the engine */
}

void periph_anc_tick(periph_t *p)
{
    uint32_t n = (uint32_t)(p->now_ms - p->ear_ms);
    int16_t ref = 0, err = 0;
    n = n > 1000u ? 10u : n; /* the first time, or the host was asleep */
    p->ear_ms = p->now_ms;
    for (n *= PER_MS; n > 0u; n--) {
        if (p->cfg.ear != NULL) {
            p->cfg.ear(p->cfg.user, p->speaker, &ref, &err);
        }
        p->speaker = ohacp_dev_anc_process(&p->dev, ref, err, 0);
    }
}

#endif
