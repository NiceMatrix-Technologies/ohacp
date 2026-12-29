/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Noise suppressor (ohacp_nr.h): weighted overlap-add with a sqrt-Hann window, 50 % overlap.
 * Per band: level and noise floor in log2 (Q12), spectral-subtraction gain from the a posteriori
 * SNR, slow release; then the bypass mix (guard rules) and the inverse transform.
 */
#include <string.h>

#include "ohacp_nr_priv.h"

#define Q15_ONE        32767
#define INIT_FRAMES    8u      /* noise floor = minimum of the first frames */
#define WARMUP_FRAMES  32u     /* stay bypassed until the estimates settle (256 ms) */
#define NOISE_RISE     22      /* noise floor rise per frame: ~2 dB/s at 125 frames/s, log2 Q12 */
#define NOISE_BIAS     2721    /* the log-domain average sits below the mean noise power: +2 dB */
#define NOISE_LIKE     8164    /* a band within 6 dB of its noise floor counts as noise */
#define LEVEL_SMOOTH   2       /* band level: average of this frame and the previous level */
#define PEAK_DECAY     33      /* speech peak decay per frame: ~3 dB/s */
#define CLEAN_ENTER    40820   /* long-term SNR 30 dB in log2 Q12: input counts as clean */
#define CLEAN_EXIT     35378   /* 26 dB */
#define CLIP_LEVEL     32700
#define CLIP_FRAMES    62u     /* ~0.5 s of bypass after clipping */
#define MIX_STEP       4096    /* bypass ramp per frame: 8 frames (64 ms) */
#define QUIET_POWER    339u    /* per-sample noise power at -65 dBFS (re a 16-bit full scale) */
#define SPEECH_BINS    65u     /* 0-4 kHz at 62.5 Hz per bin, both rates */

/* Band edges in bins (62.5 Hz each): 250 Hz bands up to 2 kHz, wider above. Narrower bands at
 * the bottom fluctuate too much on noise alone (few bins) and would let low noise through. */
#define BANDS16 16u
#define BANDS8  12u
static const uint8_t edges16[BANDS16 + 1u] = {0, 4, 8, 12, 16, 20, 24, 28, 32, 40, 48, 56, 64, 80, 96, 112, 129};
static const uint8_t edges8[BANDS8 + 1u] = {0, 4, 8, 12, 16, 20, 24, 28, 32, 40, 48, 56, 65};

static const uint8_t *band_edges(const ohacp_nr_t *st)
{
    return st->n == 256u ? edges16 : edges8;
}

int ohacp_nr_init(ohacp_nr_t *st, uint32_t rate_hz, unsigned max_atten_db)
{
    unsigned atten = max_atten_db == 0u ? 12u : max_atten_db;
    if (rate_hz != 8000u && rate_hz != 16000u) {
        return -1;
    }
    if (atten < OHACP_NR_ATTEN_MIN) {
        atten = OHACP_NR_ATTEN_MIN;
    }
    if (atten > OHACP_NR_ATTEN_MAX) {
        atten = OHACP_NR_ATTEN_MAX;
    }
    memset(st, 0, sizeof *st);
    st->n = rate_hz == 16000u ? 256u : 128u;
    st->log2n = rate_hz == 16000u ? 8u : 7u;
    st->hop = (uint16_t)(st->n / 2u);
    st->nbands = rate_hz == 16000u ? (uint8_t)BANDS16 : (uint8_t)BANDS8;
    st->enabled = 1u;
    st->floor_q15 = ohacp_nr_floor_q15[atten - OHACP_NR_ATTEN_MIN];
    st->mix_q15 = Q15_ONE; /* start bypassed until the estimates settle */
    st->quiet_q12 = ohacp_dsp_log2_q12((uint64_t)QUIET_POWER * SPEECH_BINS * (st->n / 2u));
    return 0;
}

void ohacp_nr_set_enabled(ohacp_nr_t *st, int enabled)
{
    st->enabled = enabled ? 1u : 0u;
}

void ohacp_nr_overrun(ohacp_nr_t *st)
{
    st->overrun = 1u;
}

uint16_t ohacp_nr_latency(const ohacp_nr_t *st)
{
    return st->n;
}

uint8_t ohacp_nr_status(const ohacp_nr_t *st)
{
    uint8_t s = 0;
    if (!st->enabled) {
        s |= OHACP_NR_ST_DISABLED;
    }
    if (st->clean || st->frames < WARMUP_FRAMES) {
        s |= OHACP_NR_ST_CLEAN;
    }
    if (st->clip_frames > 0u) {
        s |= OHACP_NR_ST_CLIP;
    }
    if (st->overrun) {
        s |= OHACP_NR_ST_OVERRUN;
    }
    if (s == 0u && st->mix_q15 < Q15_ONE) {
        s |= OHACP_NR_ST_ACTIVE;
    }
    return s;
}

/* v * 2^sh with rounding, saturated to 32 bits' safe range. */
static int32_t scale(int32_t v, int sh)
{
    if (sh >= 0) {
        int64_t r = (int64_t)v * ((int64_t)1 << (sh > 30 ? 30 : sh));
        return r > INT32_MAX / 2 ? INT32_MAX / 2 : (r < INT32_MIN / 2 ? INT32_MIN / 2 : (int32_t)r);
    }
    if (sh < -31) {
        return 0;
    }
    return (int32_t)(((int64_t)v + ((int64_t)1 << (-sh - 1))) / ((int64_t)1 << -sh));
}

static int16_t sat16(int32_t v)
{
    return v > 32767 ? (int16_t)32767 : (v < -32768 ? (int16_t)-32768 : (int16_t)v);
}

/* Window index step: sin(pi * k / n) = table index k * 256 / n. */
static uint32_t win_step(const ohacp_nr_t *st)
{
    return 256u / st->n;
}

/* Band levels, noise floors and gains from the spectrum (true power = sum * 2^exp2x); returns
 * the speech-band total level. */
static int32_t update_bands(ohacp_nr_t *st, int exp2x)
{
    const uint8_t *e = band_edges(st);
    uint64_t speech = 0;
    unsigned b, k;
    for (b = 0; b < st->nbands; b++) {
        uint64_t sum = 0;
        int32_t lvl, snr, g;
        for (k = e[b]; k < e[b + 1u]; k++) {
            sum += (uint64_t)((uint32_t)(st->re[k] * st->re[k]) + (uint32_t)(st->im[k] * st->im[k]));
        }
        if (e[b + 1u] <= SPEECH_BINS) {
            speech += sum;
        }
        lvl = ohacp_dsp_log2_q12(sum + 1u) - ohacp_dsp_log2_q12(e[b + 1u] - e[b]) + exp2x * 4096;
        if (st->frames < INIT_FRAMES) {
            st->noise_q12[b] = (st->frames == 0u || lvl < st->noise_q12[b]) ? lvl : st->noise_q12[b];
            st->level_q12[b] = lvl;
        } else {
            int32_t d = lvl - st->noise_q12[b];
            st->level_q12[b] += (lvl - st->level_q12[b]) / LEVEL_SMOOTH;
            /* noise floor: follow drops quickly, average frames that look like noise, and only
             * creep up during speech (so a louder room is learnt within seconds) */
            st->noise_q12[b] += d < 0 ? d / 4 : (d < NOISE_LIKE ? d / 16 : NOISE_RISE);
        }
        snr = (st->level_q12[b] - st->noise_q12[b] - NOISE_BIAS) >> 8; /* log2 units * 16 */
        g = snr <= 0 ? 0 : ohacp_nr_gain_q15[snr >= (int32_t)OHACP_NR_GAIN_STEPS ? OHACP_NR_GAIN_STEPS - 1u : (unsigned)snr];
        if (g < st->floor_q15) {
            g = st->floor_q15;
        }
        /* fast attack (speech onsets), slow release (no musical noise) */
        st->gain_q15[b] = (int16_t)(g >= st->gain_q15[b] ? g : st->gain_q15[b] - (st->gain_q15[b] - g) / 4);
    }
    return ohacp_dsp_log2_q12(speech + 1u) + exp2x * 4096;
}

/* Guard rules: clean or quiet input, clipping, overrun, disabled, warm-up -> bypass. */
static void update_guard(ohacp_nr_t *st, int32_t total)
{
    int32_t target;
    if (st->frames < INIT_FRAMES) {
        st->noise_tot_q12 = (st->frames == 0u || total < st->noise_tot_q12) ? total : st->noise_tot_q12;
        st->peak_tot_q12 = total > st->peak_tot_q12 || st->frames == 0u ? total : st->peak_tot_q12;
    } else {
        st->noise_tot_q12 = total < st->noise_tot_q12 ? st->noise_tot_q12 + (total - st->noise_tot_q12) / 4
                                                      : st->noise_tot_q12 + NOISE_RISE;
        st->peak_tot_q12 = total > st->peak_tot_q12 ? total : st->peak_tot_q12 - PEAK_DECAY;
    }
    if (st->peak_tot_q12 - st->noise_tot_q12 > CLEAN_ENTER || st->noise_tot_q12 < st->quiet_q12) {
        st->clean = 1u;
    } else if (st->peak_tot_q12 - st->noise_tot_q12 < CLEAN_EXIT && st->noise_tot_q12 > st->quiet_q12 + 4096) {
        st->clean = 0u;
    }
    if (st->clip_frames > 0u) {
        st->clip_frames--;
    }
    target = (!st->enabled || st->overrun || st->clean || st->clip_frames > 0u || st->frames < WARMUP_FRAMES) ? Q15_ONE : 0;
    if (st->mix_q15 < target) {
        st->mix_q15 = (int16_t)(st->mix_q15 + MIX_STEP > Q15_ONE ? Q15_ONE : st->mix_q15 + MIX_STEP);
    } else if (st->mix_q15 > target) {
        st->mix_q15 = (int16_t)(st->mix_q15 - MIX_STEP < 0 ? 0 : st->mix_q15 - MIX_STEP);
    }
}

static void apply_gains(ohacp_nr_t *st)
{
    const uint8_t *e = band_edges(st);
    unsigned b, k, n = st->n;
    for (b = 0; b < st->nbands; b++) {
        int32_t g = st->gain_q15[b] + (((Q15_ONE - st->gain_q15[b]) * st->mix_q15) >> 15);
        for (k = e[b]; k < e[b + 1u]; k++) {
            st->re[k] = (st->re[k] * g) >> 15;
            st->im[k] = (st->im[k] * g) >> 15;
            if (k > 0u && k < n / 2u) { /* mirror bin of the real signal */
                st->re[n - k] = (st->re[n - k] * g) >> 15;
                st->im[n - k] = (st->im[n - k] * g) >> 15;
            }
        }
    }
}

static void frame(ohacp_nr_t *st)
{
    unsigned k, n = st->n, hop = st->hop;
    uint32_t ws = win_step(st);
    int32_t peak;
    int s = 0, sh;
    unsigned d1, d2;
    for (k = 0; k < n; k++) {
        st->re[k] = ((int32_t)st->in_buf[k] * ohacp_dsp_sin(k * ws)) >> 15;
        st->im[k] = 0;
    }
    peak = ohacp_dsp_peak(st->re, st->im, n);
    if (peak == 0) { /* digital silence: a very quiet floor for the estimates, nothing to output */
        update_guard(st, update_bands(st, 0));
        if (st->frames < 0xFFFFu) {
            st->frames++;
        }
    } else {
        while ((peak << 1) <= 16383 && s < 15) { /* use the headroom: small inputs keep precision */
            peak <<= 1;
            s++;
        }
        for (k = 0; k < n; k++) {
            st->re[k] *= (int32_t)1 << s;
        }
        d1 = ohacp_dsp_fft(st->re, st->im, st->log2n);
        update_guard(st, update_bands(st, 2 * ((int)d1 - s))); /* power: twice the amplitude exponent */
        if (st->frames < 0xFFFFu) {
            st->frames++;
        }
        apply_gains(st);
        for (k = 0; k < n; k++) { /* inverse transform: FFT of the conjugate */
            st->im[k] = -st->im[k];
        }
        d2 = ohacp_dsp_fft(st->re, st->im, st->log2n);
        sh = (int)d1 + (int)d2 - s - (int)st->log2n;
        for (k = 0; k < n; k++) {
            st->ola[k] += scale((st->re[k] * ohacp_dsp_sin(k * ws)) >> 15, sh);
        }
    }
    for (k = 0; k < hop; k++) {
        st->out_buf[k] = sat16(st->ola[k]);
        st->ola[k] = st->ola[k + hop];
        st->ola[k + hop] = 0;
    }
}

void ohacp_nr_process(ohacp_nr_t *st, const int16_t *in, int16_t *out, size_t n)
{
    size_t i;
    unsigned clipped = 0;
    for (i = 0; i < n; i++) {
        int16_t x = in[i];
        out[i] = st->out_buf[st->fill];
        st->in_buf[st->n - st->hop + st->fill] = x;
        if (x >= CLIP_LEVEL || x <= -CLIP_LEVEL) {
            clipped++;
        }
        if (++st->fill == st->hop) {
            if (clipped >= 2u) {
                st->clip_frames = CLIP_FRAMES;
            }
            clipped = 0;
            frame(st);
            memmove(st->in_buf, st->in_buf + st->hop, st->hop * sizeof st->in_buf[0]);
            st->fill = 0;
        }
    }
}
