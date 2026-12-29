/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Synthetic call audio. Each source has its own tone so the tracks can be told apart by ear:
 * uplink (wearer) 440 Hz, downlink (far end) 660 Hz, mix = both at half level. Every second
 * starts with 100 ms of near-silence, so seconds can be counted and gaps heard in a recording.
 */
#include <math.h>

#include "ohacp/ohacp_registry.h"
#include "periph.h"

#define TABLE_BITS 10u
#define TABLE_N    (1u << TABLE_BITS)
#define LEVEL      9000

static int16_t table[TABLE_N];
static int table_ready;

static void table_init(void)
{
    unsigned i;
    const double two_pi = 6.283185307179586;
    for (i = 0; i < TABLE_N; i++) {
        table[i] = (int16_t)lround(sin(two_pi * (double)i / (double)TABLE_N) * LEVEL);
    }
    table_ready = 1;
}

static int32_t tone(uint32_t hz, uint32_t rate_hz, uint64_t n)
{
    uint64_t phase = (n * hz * TABLE_N / rate_hz) % TABLE_N;
    return table[phase];
}

void periph_audio(uint8_t source, uint32_t rate_hz, uint32_t first, int16_t *out, size_t n)
{
    size_t i;
    if (!table_ready) {
        table_init();
    }
    for (i = 0; i < n; i++) {
        uint64_t k = (uint64_t)first + i;
        int32_t v;
        if (source == OHACP_SOURCE_UPLINK) {
            v = tone(440u, rate_hz, k);
        } else if (source == OHACP_SOURCE_DOWNLINK) {
            v = tone(660u, rate_hz, k);
        } else {
            v = (tone(440u, rate_hz, k) + tone(660u, rate_hz, k)) / 2;
        }
        if (k % rate_hz < rate_hz / 10u) { /* first 100 ms of every second */
            v /= 32;
        }
        out[i] = (int16_t)v;
    }
}
