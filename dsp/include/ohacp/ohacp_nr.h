/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Single-channel noise suppressor (ADR-0013): fixed-point C99, integer arithmetic only, static
 * state, no allocation, bit-exact on every platform. For the call uplink after the chip's own
 * processing, the recording branch on the earphone, or recordings on the phone.
 *
 * "Never worse" rules, built in (the call must not get less clear):
 *  - gains are at most 1 and at least the configured floor (default -12 dB): speech is never
 *    amplified and never removed completely;
 *  - clean input (long-term SNR above about 30 dB) or a very quiet room fades to bypass: nothing
 *    to remove, so nothing is touched;
 *  - clipping in the input fades to bypass for about half a second;
 *  - ohacp_nr_overrun() (the platform missed its deadline) latches bypass until ohacp_nr_init();
 *  - every change of gain or bypass is ramped over several frames: no clicks.
 * Bypass still runs the transform so the delay never changes; the output is then the delayed
 * input up to rounding.
 *
 * 8 or 16 kHz, 8 ms hop; delay ohacp_nr_latency() samples (16 ms at both rates).
 * Cost (compile estimates in tools/size; not measured on a chip): see dsp/README.md.
 */
#ifndef OHACP_NR_H
#define OHACP_NR_H

#include <stddef.h>
#include <stdint.h>

#define OHACP_NR_FFT_MAX   256u
#define OHACP_NR_BANDS_MAX 16u

/* ohacp_nr_status() bits */
#define OHACP_NR_ST_ACTIVE   0x01u /* suppressing (not bypassed) */
#define OHACP_NR_ST_DISABLED 0x02u /* ohacp_nr_set_enabled(st, 0) */
#define OHACP_NR_ST_CLEAN    0x04u /* bypass: input already clean or quiet */
#define OHACP_NR_ST_CLIP     0x08u /* bypass: recent clipping */
#define OHACP_NR_ST_OVERRUN  0x10u /* bypass: platform reported a missed deadline */

typedef struct {
    uint16_t n;          /* FFT size: 256 (16 kHz) or 128 (8 kHz) */
    uint16_t hop;        /* n / 2 */
    uint8_t log2n;
    uint8_t nbands;
    uint8_t enabled;
    uint8_t overrun;
    uint16_t clip_frames;   /* frames of clip bypass left */
    uint16_t frames;        /* frames seen, saturating */
    uint8_t clean;          /* clean-input bypass (with hysteresis) */
    int16_t floor_q15;      /* lowest gain */
    int16_t mix_q15;        /* 0 = suppress, 32767 = bypass; ramps */
    int32_t quiet_q12;      /* noise level below which the room counts as quiet */
    int32_t noise_q12[OHACP_NR_BANDS_MAX];   /* noise level per band, log2 Q12 */
    int32_t level_q12[OHACP_NR_BANDS_MAX];   /* smoothed band level, log2 Q12 */
    int16_t gain_q15[OHACP_NR_BANDS_MAX];
    int32_t noise_tot_q12, peak_tot_q12;     /* speech band totals for the clean test */
    uint16_t fill;                           /* samples waiting in in_buf */
    int16_t in_buf[OHACP_NR_FFT_MAX];        /* last n input samples */
    int32_t ola[OHACP_NR_FFT_MAX];           /* overlap-add accumulator */
    int16_t out_buf[OHACP_NR_FFT_MAX / 2u];  /* finished output waiting to be read */
    int32_t re[OHACP_NR_FFT_MAX], im[OHACP_NR_FFT_MAX]; /* transform scratch */
} ohacp_nr_t;

/*
 * rate_hz: 8000 or 16000. max_atten_db: largest attenuation, 6..20 (0 = default 12).
 * Returns 0, or -1 for an unsupported rate. Starts enabled.
 */
int ohacp_nr_init(ohacp_nr_t *st, uint32_t rate_hz, unsigned max_atten_db);

/* Ramps to bypass (0) or back to suppression (1); the delay stays the same. */
void ohacp_nr_set_enabled(ohacp_nr_t *st, int enabled);

/* Processes n samples; out may equal in. Output lags input by ohacp_nr_latency() samples. */
void ohacp_nr_process(ohacp_nr_t *st, const int16_t *in, int16_t *out, size_t n);

/* The platform missed a processing deadline: bypass from now on (latched until init). */
void ohacp_nr_overrun(ohacp_nr_t *st);

uint8_t ohacp_nr_status(const ohacp_nr_t *st);
uint16_t ohacp_nr_latency(const ohacp_nr_t *st);

#endif /* OHACP_NR_H */
