/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* ohacp-periph: synthetic capture paced in real time, the call uplink path, device timers. */
#include "periph.h"

#include "ohacp/ohacp_registry.h"

#define PCM_CHUNK 480u

static const uint8_t sources[] = {OHACP_SOURCE_UPLINK, OHACP_SOURCE_DOWNLINK, OHACP_SOURCE_MIX};

/* Synthetic call audio of one source. The uplink passes the call uplink path (recording notice,
 * spec 5.11) before it is captured, on its own or inside the mix (a layout captures either the
 * uplink or the mix, never both, so the path runs once per sample). */
static void call_audio(periph_t *p, uint8_t source, uint32_t rate_hz, uint32_t first, int16_t *pcm,
                       uint32_t n)
{
    int16_t down[PCM_CHUNK];
    uint32_t i;
    if (source == OHACP_SOURCE_DOWNLINK) {
        periph_audio(source, rate_hz, first, pcm, n);
        return;
    }
    periph_audio(OHACP_SOURCE_UPLINK, rate_hz, first, pcm, n);
    ohacp_dev_uplink_process(&p->dev, pcm, n, rate_hz);
    if (source == OHACP_SOURCE_MIX) {
        periph_audio(OHACP_SOURCE_DOWNLINK, rate_hz, first, down, n);
        for (i = 0; i < n; i++) {
            pcm[i] = (int16_t)(((int32_t)pcm[i] + down[i]) / 2);
        }
    }
}

/* Captures the synthetic PCM that is due for one source (real-time paced). */
static void capture(periph_t *p, uint8_t source)
{
    ohacp_capture_need_t need;
    int16_t pcm[PCM_CHUNK];
    uint32_t due;
    ohacp_dev_capture_need(&p->dev, source, &need);
    if (need.mode != OHACP_CAPTURE_PCM || need.rate_hz == 0u) {
        p->cap_on[source] = 0; /* passthrough frames are not emulated: none are declared */
        return;
    }
    if (!p->cap_on[source]) {
        p->cap_on[source] = 1;
        p->cap_start_ms[source] = p->now_ms;
        p->cap_samples[source] = 0;
    } else if (p->cap_rate[source] != need.rate_hz) { /* another configuration: go on from the same time */
        p->cap_samples[source] = (uint32_t)((uint64_t)p->cap_samples[source] * need.rate_hz / p->cap_rate[source]);
    }
    p->cap_rate[source] = need.rate_hz;
    due = (uint32_t)((uint64_t)(p->now_ms - p->cap_start_ms[source]) * need.rate_hz / 1000u);
    if (due - p->cap_samples[source] > need.rate_hz) { /* host was asleep: skip, do not burst */
        p->cap_samples[source] = due - need.rate_hz / 10u;
    }
    while (p->cap_samples[source] < due) {
        uint32_t n = due - p->cap_samples[source];
        uint64_t t_us = (uint64_t)p->cap_start_ms[source] * 1000u +
                        (uint64_t)p->cap_samples[source] * 1000000u / need.rate_hz;
        n = n < PCM_CHUNK ? n : PCM_CHUNK;
        call_audio(p, source, need.rate_hz, p->cap_samples[source], pcm, n);
        ohacp_dev_capture_pcm(&p->dev, source, pcm, n, t_us);
        p->cap_samples[source] += n;
    }
}

void periph_tick(periph_t *p, uint32_t now_ms)
{
    unsigned i;
    p->now_ms = now_ms;
    for (i = 0; i < sizeof sources; i++) {
        capture(p, sources[i]);
    }
#if OHACP_CFG_ANC_DEBUG
    periph_anc_tick(p);
#endif
    if (!periph_stalled(p, now_ms)) {
        ohacp_dev_poll(&p->dev);
    }
    periph_notice_tick(p);
    if (p->dev.rec.state != p->last_rec_state || p->dev.rec.id != p->last_rec_id) {
        p->last_rec_state = p->dev.rec.state;
        p->last_rec_id = p->dev.rec.id;
        periph_logf(p, "* Recording %lu: state %u, retention %u", (unsigned long)p->dev.rec.id,
                    (unsigned)p->dev.rec.state, (unsigned)p->dev.rec.retention);
    }
}
