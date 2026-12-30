/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Recordings of the microphone of an ear simulator. It runs on the clock of the sound card, not on that of the
 * earphone, so only levels are used (ADR-0014). */
#include <math.h>
#include <stdlib.h>

#include "oad_os.h"
#include "oad_priv.h"

#define SIXTH 1.0594630943592953 /* half a sixth of an octave */

static double db(double power)
{
    return 10.0 * log10(power > 1e-30 ? power : 1e-30);
}

/* The spectrum of a file; stretches of about 1.4 s, shorter when the recording is. */
static int spectrum(const char *wav, oad_spectrum_t *s, double *peak, char err[OAD_ERR_MAX])
{
    char why[OAD_ERR_MAX];
    double *x, most = 0.0;
    uint32_t rate, seg = 65536u;
    size_t n, i;
    int rc;
    if (oad_wav_load_mono(wav, &x, &n, &rate, why) != 0) {
        return oad_fail(err, "%.120s: %.120s", wav, why);
    }
    for (i = 0; i < n; i++) {
        most = fabs(x[i]) > most ? fabs(x[i]) : most;
    }
    while (seg > 4096u && n < 2u * (size_t)seg) {
        seg /= 2u;
    }
    rc = oad_spectrum_make(s, x, n, rate, seg);
    free(x);
    if (peak != NULL) {
        *peak = most;
    }
    return rc == 0 ? 0 : oad_fail(err, "%.160s: too short", wav);
}

/* Lowest difference of the octaves from 125 Hz to 4 kHz. */
static double margin(const oad_spectrum_t *loud, const oad_spectrum_t *quiet)
{
    double f, low = 99.0;
    for (f = 125.0; f <= 4000.0; f *= 2.0) {
        double d = db(oad_spectrum_band(loud, f / sqrt(2.0), f * sqrt(2.0))) -
                   db(oad_spectrum_band(quiet, f / sqrt(2.0), f * sqrt(2.0)));
        low = d < low ? d : low;
    }
    return low;
}

static int save(const char *csv, const oad_spectrum_t *s, const oad_spectrum_t *q, double pa, double top)
{
    static oad_grid_t g;
    FILE *fp;
    uint32_t i;
    if (oad_grid_init(&g, 3.0 * top, 20.0, top, 384u) != 0 || (fp = oad_fopen(csv, "w")) == NULL) {
        return -1;
    }
    fprintf(fp, "# unit %s\nfreq_hz,re,im,coherence\n", pa > 0.0 ? "Pa" : "FS");
    for (i = 0; i < g.n; i++) {
        double power = oad_spectrum_band(s, g.f[i] / SIXTH, g.f[i] * SIXTH);
        double rest = q != NULL ? oad_spectrum_band(q, g.f[i] / SIXTH, g.f[i] * SIXTH) : 0.0;
        double sure = power > 0.0 && rest < power ? 1.0 - rest / power : 0.0; /* the part that is the noise */
        fprintf(fp, "%.6f,%.12g,0,%.6f\n", g.f[i], sqrt(power) * (pa > 0.0 ? pa : 1.0), sure);
    }
    return fclose(fp) == 0 ? 0 : -1;
}

int oad_ear_level(const char *wav, const char *quiet, double full_scale_pa, const char *csv, oad_ear_t *out,
                  char err[OAD_ERR_MAX])
{
    oad_spectrum_t s = {0}, q = {0};
    double top;
    int rc = oad_new_file(csv, err);
    if (rc != 0 || spectrum(wav, &s, &out->peak, err) != 0) {
        return -1;
    }
    if (quiet != NULL && spectrum(quiet, &q, NULL, err) != 0) {
        oad_spectrum_free(&s);
        return -1;
    }
    top = 0.98 * s.width_hz * s.bins;
    top = top < 20000.0 ? top : 20000.0;
    out->margin_db = quiet != NULL ? margin(&s, &q) : 99.0;
    out->level_db = db(oad_spectrum_band(&s, 20.0, top)) +
                    (full_scale_pa > 0.0 ? 20.0 * log10(full_scale_pa / 20e-6) : 0.0);
    if (save(csv, &s, quiet != NULL ? &q : NULL, full_scale_pa, top) != 0) {
        rc = oad_fail(err, "%.200s cannot be written", csv);
    }
    oad_spectrum_free(&s);
    oad_spectrum_free(&q);
    return rc;
}

int oad_ear_change(const char *off, const char *on, oad_ear_change_t *out, char err[OAD_ERR_MAX])
{
    oad_spectrum_t a = {0}, b = {0};
    double sum = 0.0, peak;
    uint32_t i, middle = 0;
    if (spectrum(off, &a, &out->peak, err) != 0) {
        return -1;
    }
    if (spectrum(on, &b, &peak, err) != 0) {
        oad_spectrum_free(&a);
        return -1;
    }
    out->peak = peak > out->peak ? peak : out->peak;
    out->level_db = db(oad_spectrum_band(&a, 20.0, 0.98 * a.width_hz * a.bins));
    out->n = 0;
    out->boost_db = out->boost_hz = 0.0;
    for (i = 0; i < OAD_EAR_BANDS; i++) {
        double f = 50.0 * pow(2.0, i / 6.0), d;
        if (f * SIXTH > 0.9 * a.width_hz * a.bins || f * SIXTH > 0.9 * b.width_hz * b.bins) {
            break;
        }
        d = db(oad_spectrum_band(&b, f / SIXTH, f * SIXTH)) - db(oad_spectrum_band(&a, f / SIXTH, f * SIXTH));
        out->f[out->n] = f;
        out->db[out->n++] = d;
        if (f >= 100.0 && f <= 1000.0) {
            sum += d;
            middle++;
        }
        if (d > out->boost_db) {
            out->boost_db = d;
            out->boost_hz = f;
        }
    }
    oad_spectrum_free(&a);
    oad_spectrum_free(&b);
    if (middle == 0u) {
        return oad_fail(err, "%.160s: the sample rate is too low", off);
    }
    out->mean_db = sum / middle;
    return 0;
}

int oad_ear_tone(const char *wav, double *rms, char err[OAD_ERR_MAX])
{
    oad_spectrum_t s = {0};
    double all, tone;
    if (spectrum(wav, &s, NULL, err) != 0) {
        return -1;
    }
    all = oad_spectrum_band(&s, 100.0, 0.98 * s.width_hz * s.bins);
    tone = oad_spectrum_band(&s, 1000.0 / 1.06, 1000.0 * 1.06);
    oad_spectrum_free(&s);
    if (tone < 1e-9 || tone < 0.7 * all) { /* quieter than -90 dB, or something else is louder */
        return oad_fail(err, "no 1 kHz tone: %.0f dB of %.0f dB full scale", db(tone), db(all));
    }
    *rms = sqrt(tone);
    return 0;
}
