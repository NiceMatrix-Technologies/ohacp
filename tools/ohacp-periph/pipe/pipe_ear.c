/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "pipe_ear.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "plant.h"

static struct {
    int ready;
    unsigned fit, level;
    double speaker, outer; /* 1: as measured */
    char later[32];        /* a command and the samples until it comes */
    uint32_t wait;
    uint32_t lcg, own;
    double lp;
    path_t pr, pe, ps;
    path_state_t sr, se, ss;
} g;

static void wear(unsigned fit)
{
    g.fit = fit;
    plant_fitting(fit, &g.pr, &g.pe, &g.ps);
    g.ps.delay -= 1u; /* the emulator hands over the speaker sample one period later: part of the path */
    memset(&g.sr, 0, sizeof g.sr);
    memset(&g.se, 0, sizeof g.se);
    memset(&g.ss, 0, sizeof g.ss);
    g.speaker = g.outer = 1.0;
    g.ready = 1;
}

static int16_t mic(double v)
{
    g.own = g.own * 1664525u + 1013904223u;
    v += 4.0 * ((double)(g.own >> 8) / 8388608.0 - 1.0); /* noise of its own, -83 dBFS */
    return (int16_t)lrint(v > 32767.0 ? 32767.0 : v < -32768.0 ? -32768.0 : v);
}

void pipe_ear(void *user, int16_t speaker, int16_t *ref, int16_t *err)
{
    double w;
    (void)user;
    if (!g.ready) {
        wear(0);
    }
    if (g.wait > 0u && --g.wait == 0u) {
        (void)pipe_ear_command(g.later);
    }
    g.lcg = g.lcg * 1664525u + 1013904223u;
    w = ((double)(g.lcg >> 8) / 8388608.0 - 1.0) * (double)g.level;
    g.lp = 0.8 * g.lp + 0.2 * w;
    w = g.lp + 0.1 * w;
    *ref = mic(g.outer * plant_step(&g.pr, &g.sr, w));
    *err = mic(plant_step(&g.pe, &g.se, w) + plant_step(&g.ps, &g.ss, g.speaker * speaker));
}

int pipe_ear_command(const char *line)
{
    unsigned v;
    if (!g.ready) {
        wear(0);
    }
    if (sscanf(line, "later %u %31[^\n]", &v, g.later) == 2 && v > 0u && v <= 60000u) {
        g.wait = v * 48u;
        return 1;
    }
    if (sscanf(line, "noise %u", &v) == 1) {
        g.level = v > 20000u ? 20000u : v;
        return 1;
    }
    if (sscanf(line, "fit %u", &v) == 1 && v >= 1u && v <= PLANT_FITTINGS) {
        wear(v - 1u);
        return 1;
    }
    if (sscanf(line, "speaker %u", &v) == 1 && v <= 1000u) {
        g.speaker = v / 100.0;
        return 1;
    }
    if (sscanf(line, "outer %u", &v) == 1 && v <= 1000u) {
        g.outer = v / 100.0;
        return 1;
    }
    return 0;
}
