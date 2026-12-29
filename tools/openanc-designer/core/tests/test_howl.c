/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Howling in made-up recordings: found with its length, and not mistaken for what else a protection test
 * brings with it (hands on the earphone, an impact, a whistle in the room). */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "oad_app.h"
#include "oad_io.h"
#include "ohacp_test.h"

#define FILE_NAME "oad_test_howl.wav"
#define PI        3.14159265358979323846

typedef struct {
    double hz, from_ms, ms;     /* the tone; it grows by 20 dB in 8 ms and ends within 10 ms */
    double inner, outer;        /* its amplitude at the microphones, full scale = 1 */
    double again_ms;            /* a second one that starts here and lasts half as long, 0: none */
    double rumble, impact;      /* 30 Hz at the inner microphone; a burst of noise at 500 ms at both */
} scene_t;

static void put(uint8_t *p, unsigned long v, unsigned bytes)
{
    unsigned i;
    for (i = 0; i < bytes; i++) {
        p[i] = (uint8_t)(v >> (8u * i));
    }
}

static double tone(const scene_t *s, double ms, double from, double lasts)
{
    double t = ms - from, up;
    if (t < 0.0 || t >= lasts + 10.0) {
        return 0.0;
    }
    up = 0.01 * pow(10.0, t / 8.0);
    return sin(2.0 * PI * s->hz * ms / 1000.0) * (up < 1.0 ? up : 1.0) * (t > lasts ? 1.0 - (t - lasts) / 10.0 : 1.0);
}

/* One second at the given rate. */
static oad_howl_t look(const scene_t *s, unsigned rate)
{
    uint8_t head[44], frame[4];
    char err[OAD_ERR_MAX];
    oad_howl_t out = {-1.0, -1.0};
    uint32_t lcg = 1u, i;
    FILE *fp = fopen(FILE_NAME, "wb");
    CHECK(fp != NULL);
    if (fp == NULL) {
        return out;
    }
    memcpy(head, "RIFF    WAVEfmt ", 16u);
    put(head + 4, 36u + 4u * rate, 4u);
    put(head + 16, 16u, 4u);
    put(head + 20, 1u, 2u);
    put(head + 22, 2u, 2u);
    put(head + 24, rate, 4u);
    put(head + 28, 4u * rate, 4u);
    put(head + 32, 4u, 2u);
    put(head + 34, 16u, 2u);
    memcpy(head + 36, "data", 4u);
    put(head + 40, 4u * rate, 4u);
    CHECK(fwrite(head, 1u, sizeof head, fp) == sizeof head);
    for (i = 0; i < rate; i++) {
        double ms = i * 1000.0 / rate, noise, both, t = tone(s, ms, s->from_ms, s->ms), x, y;
        lcg = lcg * 1664525u + 1013904223u;
        noise = (double)(lcg >> 8) / 8388608.0 - 1.0;
        t += s->again_ms > 0.0 ? tone(s, ms, s->again_ms, 0.5 * s->ms) : 0.0;
        both = noise * (0.003 + (ms >= 500.0 ? s->impact * exp(-(ms - 500.0) / 15.0) : 0.0));
        x = both + s->outer * t;
        y = 0.5 * both + s->inner * t + s->rumble * sin(2.0 * PI * 30.0 * ms / 1000.0);
        put(frame, (unsigned long)(int)lrint(32767.0 * x) & 0xFFFFu, 2u);
        put(frame + 2, (unsigned long)(int)lrint(32767.0 * y) & 0xFFFFu, 2u);
        CHECK(fwrite(frame, 1u, 4u, fp) == 4u);
    }
    CHECK(fclose(fp) == 0);
    CHECK(oad_howl_from_wav(FILE_NAME, &out, err) == 0);
    return out;
}

static int near(double v, double want, double off)
{
    return fabs(v - want) <= off;
}

int main(void)
{
    static const unsigned rates[] = {48000u, 16000u};
    char err[OAD_ERR_MAX], *json;
    oad_howl_t h;
    unsigned i;
    for (i = 0; i < 2u; i++) {
        const scene_t quiet = {1000.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
        const scene_t hands = {1000.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.5, 0.0};
        const scene_t impact = {1000.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.9};
        const scene_t whistle = {2500.0, 200.0, 300.0, 0.2, 0.2, 0.0, 0.0, 0.0};
        const scene_t faint = {2500.0, 200.0, 300.0, 0.002, 0.0, 0.0, 0.0, 0.0};
        const scene_t brief = {2500.0, 303.0, 40.0, 0.5, 0.05, 0.0, 0.1, 0.0};
        const scene_t low = {600.0, 303.0, 60.0, 0.3, 0.03, 0.0, 0.0, 0.0};
        const scene_t lasting = {3100.0, 100.0, 850.0, 0.5, 0.05, 0.0, 0.0, 0.0};
        const scene_t twice = {2000.0, 100.0, 80.0, 0.5, 0.05, 400.0, 0.0, 0.0};
        CHECK(look(&quiet, rates[i]).longest_ms == 0.0);
        CHECK(look(&hands, rates[i]).longest_ms == 0.0);
        CHECK(look(&impact, rates[i]).longest_ms == 0.0);
        CHECK(look(&whistle, rates[i]).longest_ms == 0.0);
        CHECK(look(&faint, rates[i]).longest_ms == 0.0);
        /* 8 ms below -20 dB at the beginning; at the end it falls to -20 dB within 9 ms */
        h = look(&brief, rates[i]);
        CHECK(near(h.longest_ms, 41.0, 3.0) && near(h.falls_ms, 35.0, 3.0));
        h = look(&low, rates[i]);
        CHECK(near(h.longest_ms, 61.0, 4.0));
        h = look(&lasting, rates[i]);
        CHECK(near(h.longest_ms, 851.0, 4.0));
        h = look(&twice, rates[i]);
        CHECK(near(h.longest_ms, 81.0, 4.0));
    }
    json = oad_app_howl(FILE_NAME);
    CHECK(json != NULL && strstr(json, "\"longest_ms\"") != NULL && strstr(json, "\"ok\"") != NULL);
    oad_app_free(json);
    CHECK(remove(FILE_NAME) == 0);
    CHECK(oad_howl_from_wav(FILE_NAME, &h, err) != 0);
    return ohacp_test_report("oad_howl");
}
