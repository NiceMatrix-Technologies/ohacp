/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Internals of the noise suppressor: tables, fixed-point FFT and log2 helpers. */
#ifndef OHACP_NR_PRIV_H
#define OHACP_NR_PRIV_H

#include <stdint.h>

#include "ohacp/ohacp_nr.h"

#define OHACP_DSP_SINE_PERIOD 512u
#define OHACP_NR_GAIN_STEPS   128u

extern const int16_t ohacp_dsp_sine_q15[OHACP_DSP_SINE_PERIOD / 4u + 1u];
extern const int16_t ohacp_nr_gain_q15[OHACP_NR_GAIN_STEPS];
#define OHACP_NR_ATTEN_MIN 6u
#define OHACP_NR_ATTEN_MAX 20u
extern const int16_t ohacp_nr_floor_q15[OHACP_NR_ATTEN_MAX - OHACP_NR_ATTEN_MIN + 1u];

/* sin(2*pi*i/512) in Q15 for any i (wraps). */
int16_t ohacp_dsp_sin(uint32_t i);
int16_t ohacp_dsp_cos(uint32_t i);

/*
 * In-place forward complex FFT of n = 2^log2n points (n <= 512) with block floating point:
 * inputs must fit in 16 bits signed; every stage halves the data when it could overflow.
 * Returns the number of halvings (the true result is the output times 2^return).
 */
unsigned ohacp_dsp_fft(int32_t *re, int32_t *im, unsigned log2n);

/* log2(x) in Q12 for x > 0 (about 0.004 accuracy); 0 for x == 0. */
int32_t ohacp_dsp_log2_q12(uint64_t x);

/* Largest |re|, |im| of n values. */
int32_t ohacp_dsp_peak(const int32_t *re, const int32_t *im, unsigned n);

#endif /* OHACP_NR_PRIV_H */
