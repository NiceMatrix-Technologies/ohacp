/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Measurement sweep (spec 3.13): the stimulus the earphone plays for ANC_MEASURE, one sample at a
 * time in integer arithmetic. The design tool generates the same samples as its reference signal.
 */
#ifndef OHACP_SWEEP_H
#define OHACP_SWEEP_H

#include <stdint.h>

typedef struct {
    uint16_t start_hz;    /* 1 .. below rate / 2 */
    uint16_t amplitude;   /* peak, 1 .. 32767 */
    uint32_t growth;      /* 2^32 * ln(f_end / f_start) / samples of one sweep */
    uint16_t duration_ms; /* one sweep, at least 20 */
    uint16_t pause_ms;    /* silence after it */
} ohacp_sweep_params_t;

typedef struct {
    uint64_t step0, step; /* phase per sample, Q48 */
    uint32_t phase, growth;
    uint32_t len, period; /* samples: sweep, sweep and pause */
    uint32_t n;           /* position in the period */
    uint16_t amplitude, fade;
} ohacp_sweep_t;

void ohacp_sweep_init(ohacp_sweep_t *s, const ohacp_sweep_params_t *p, uint32_t rate_hz);
/* The next sample; sweep and pause repeat for ever. */
int16_t ohacp_sweep_next(ohacp_sweep_t *s);

#endif /* OHACP_SWEEP_H */
