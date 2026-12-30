/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * OpenANC engine (ADR-0013): active noise cancellation and transparency for chips without ANC
 * hardware that give the firmware a low-latency, per-sample path from the microphones to the
 * speaker. Chips with their own ANC use it instead (port.noise_apply).
 *
 *   anti-noise = limit(gain_ramp * (FF(ref) * ff_gain + FB(err - MUS(music)) * fb_gain))
 *
 * FF: feedforward filter on the outer (reference) microphone; transparency uses this path with a
 * pass-through filter. FB: feedback filter on the inner (error) microphone after removing the
 * music the speaker plays (MUS models the speaker-to-error-mic path). All filters are biquad
 * cascades with Q2.29 coefficients, designed and measured per earphone model on an ear simulator.
 *
 * Protection (latched until the next ohacp_anc_select with parameters; the output fades out):
 *  - the output keeps hitting its limit (OHACP_ANC_ST_UNSTABLE);
 *  - the error microphone gets much louder relative to the reference than when the parameters
 *    took effect, while the output is not far below its limit: the loop makes things worse or howls
 *    (OHACP_ANC_ST_UNSTABLE). A weak output cannot be the cause: then the place got quiet and only the
 *    noise of the microphones is left, or the wearer speaks or walks;
 *  - a microphone is stuck at full scale (OHACP_ANC_ST_MIC).
 * Every start, stop and parameter change ramps over 20 ms. The parameters are compiled into the
 * firmware; they are never received over the air.
 *
 * Not for production without acoustic measurement on the target earphone (ADR-0013).
 */
#ifndef OHACP_ANC_H
#define OHACP_ANC_H

#include <stdint.h>

#define OHACP_ANC_BIQUADS 6u

/* y = b0 x + b1 x[-1] + b2 x[-2] - a1 y[-1] - a2 y[-2], coefficients Q2.29 (range +-4). */
typedef struct {
    int32_t b0, b1, b2, a1, a2;
} ohacp_biquad_t;

typedef struct {
    uint8_t nff, nfb, nmus;                 /* biquads used in each path (0 = path off) */
    ohacp_biquad_t ff[OHACP_ANC_BIQUADS];
    ohacp_biquad_t fb[OHACP_ANC_BIQUADS];
    ohacp_biquad_t mus[OHACP_ANC_BIQUADS];
    int16_t ff_gain, fb_gain;               /* Q15, at most 1.0 */
    int16_t out_limit;                      /* largest |anti-noise| sample, > 0 */
} ohacp_anc_params_t;

/* ohacp_anc_status() */
#define OHACP_ANC_ST_ACTIVE   0x01u /* parameters in effect (possibly still ramping) */
#define OHACP_ANC_ST_UNSTABLE 0x02u /* stopped: saturation or the loop made it worse */
#define OHACP_ANC_ST_MIC      0x04u /* stopped: a microphone is stuck */

typedef struct {
    int32_t x1, x2, y1, y2;
    int32_t e1, e2; /* last two rounding remainders (Q29), fed back: see ohacp_anc.c */
} ohacp_biquad_state_t;

typedef struct {
    uint32_t rate_hz;
    const ohacp_anc_params_t *p;            /* in effect */
    const ohacp_anc_params_t *volatile next; /* requested; taken at zero gain */
    volatile uint8_t change;                /* a request is pending */
    volatile uint8_t stopped;               /* OHACP_ANC_ST_UNSTABLE / _MIC */
    int32_t gain_q15;                       /* ramp */
    int32_t step;
    ohacp_biquad_state_t ff[OHACP_ANC_BIQUADS], fb[OHACP_ANC_BIQUADS], mus[OHACP_ANC_BIQUADS];
    /* monitor (one window = 10 ms) */
    uint32_t win, n, sat;
    uint64_t e_ref, e_err, e_out;
    uint32_t ref_rail, err_rail;
    int32_t ratio0_q12;                     /* log2(err/ref) after the parameters took effect */
    uint8_t ratio_known, settle, worse, saturated;
} ohacp_anc_t;

/* rate_hz: the sample rate of the low-latency path (8 kHz .. 384 kHz). Starts off. */
void ohacp_anc_init(ohacp_anc_t *a, uint32_t rate_hz);

/* Switches to p (NULL = off) through zero gain; clears a protection stop. Any task. */
void ohacp_anc_select(ohacp_anc_t *a, const ohacp_anc_params_t *p);

/* One sample of the low-latency path (interrupt / DSP): reference mic, error mic and the music
 * sample sent to the speaker; returns the anti-noise sample to add to the speaker signal. */
int16_t ohacp_anc_process(ohacp_anc_t *a, int16_t ref, int16_t err, int16_t music);

uint8_t ohacp_anc_status(const ohacp_anc_t *a);

/* 1 if the parameters are within the format (at most OHACP_ANC_BIQUADS per path, gains 0..1.0,
 * 0 < out_limit <= max_out_limit) and every section is stable, else 0. */
int ohacp_anc_params_ok(const ohacp_anc_params_t *p, int16_t max_out_limit);

#endif /* OHACP_ANC_H */
