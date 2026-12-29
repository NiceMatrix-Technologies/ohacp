/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * CVSD decoder for HFP narrowband call frames (spec 4.3 codec CVSD): a 64 kbit/s bitstream,
 * one bit per 64 kHz sample, eight bits per 8 kHz output sample. Reconstruction follows the
 * Bluetooth Core Specification (Vol 2, Part B, CVSD): step size with syllabic companding
 * (J = K = 4, delta_min = 10, delta_max = 1280, beta = 1 - 1/1024), accumulator leak
 * h = 1 - 1/32; then a 32-tap low-pass FIR (cut-off 3.6 kHz) and decimation by 8.
 *
 * Bit order: the earliest bit is bit 0 of the first byte (spec 4.3, to be verified on hardware
 * in M0); a set bit is a positive step. State carries over between frames of a segment; reset
 * it when a segment starts. Fixed point, no allocation.
 */
#ifndef OHACP_CVSD_H
#define OHACP_CVSD_H

#include <stddef.h>
#include <stdint.h>

#define OHACP_CVSD_FIR_TAPS 32u

typedef struct {
    int32_t delta;  /* step size, Q10 */
    int32_t acc;    /* x^(k), Q10 */
    uint8_t bits;   /* last bits, newest in bit 0 */
    uint8_t pos;    /* FIR history write position */
    int16_t hist[OHACP_CVSD_FIR_TAPS];
} ohacp_cvsd_t;

void ohacp_cvsd_reset(ohacp_cvsd_t *s);

/* Decodes n bytes into n PCM samples at 8 kHz. */
void ohacp_cvsd_decode(ohacp_cvsd_t *s, const uint8_t *in, size_t n, int16_t *pcm);

#endif /* OHACP_CVSD_H */
