/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * OpenANC Designer core (ADR-0014): turns measured acoustic paths into OpenANC engine parameters.
 * Host-only C99 with double precision; fixed-size structures (no allocation in the API) so the
 * desktop app can call it through FFI.
 *
 * Paths (all captured synchronously by the earphone, ADR-0014 section 2), per fitting:
 *   R = error mic / reference mic for external noise (the primary path seen through the outer mic)
 *   S = error mic / speaker drive at the engine's anti-noise injection point (secondary path)
 * Engine (dsp/include/ohacp/ohacp_anc.h): y = FF(ref) + FB(err - MUS(music)). With ANC on, the
 * noise at the error mic changes by e/d = (1 + S*FF/R) / (1 - S*FB) (oad_predict()).
 * Everything computed here is a prediction from measurements; only measurement on the earphone
 * with the parameters loaded tells the real result.
 */
#ifndef OAD_H
#define OAD_H

#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_anc.h"

#define OAD_MAX_BINS     512u
#define OAD_MAX_SECTIONS OHACP_ANC_BIQUADS
#define OAD_MAX_FITTINGS 8u

typedef struct {
    double re, im;
} oad_c;

/* Log-spaced design grid shared by every response of a project. */
typedef struct {
    uint32_t n;
    double rate_hz; /* engine path sample rate */
    double f[OAD_MAX_BINS];
} oad_grid_t;

/* Frequency response on a grid; coh = coherence 0..1 (1 when unknown). */
typedef struct {
    uint32_t n;
    oad_c h[OAD_MAX_BINS];
    double coh[OAD_MAX_BINS];
} oad_frd_t;

/* One biquad in double precision: y = b0 x + b1 x1 + b2 x2 - a1 y1 - a2 y2. */
typedef struct {
    double b0, b1, b2, a1, a2;
} oad_biquad_t;

typedef struct {
    uint32_t n;
    oad_biquad_t s[OAD_MAX_SECTIONS];
} oad_cascade_t;

/* ---- complex helpers (oad_grid.c) ---- */
oad_c oad_cmul(oad_c a, oad_c b);
oad_c oad_cdiv(oad_c a, oad_c b);
double oad_cabs(oad_c a);
double oad_db(oad_c a);

/* ---- grid and responses (oad_grid.c) ---- */
/* n log-spaced points from f_lo to f_hi (f_hi <= 0.49 * rate). Returns 0, or -1 on bad input. */
int oad_grid_init(oad_grid_t *g, double rate_hz, double f_lo, double f_hi, uint32_t n);
/* Interpolates (frequency, response) pairs (ascending f) onto the grid: log-magnitude and unwrapped
 * phase linear in log frequency; outside the data the end values are held. */
int oad_frd_from_points(const oad_grid_t *g, const double *f, const oad_c *h, const double *coh, size_t n,
                        oad_frd_t *out);
/* CSV "freq_hz,re,im[,coherence]", ascending, one header line allowed, lines starting with '#'
 * ignored. Refuses unreadable lines and data that do not cover the grid. Returns 0 or -1. */
int oad_frd_load_csv(const char *path, const oad_grid_t *g, oad_frd_t *out);
int oad_frd_save_csv(const char *path, const oad_grid_t *g, const oad_frd_t *r);

/* ---- transfer function estimation (oad_tf.c) ---- */
/* H1 = Sxy / Sxx and coherence by Welch averaging (Hann, 50 % overlap, seg_len a power of two
 * 256..65536) of two synchronous signals, interpolated onto the grid. Returns 0, or -1. */
int oad_tf_estimate(const oad_grid_t *g, const double *x, const double *y, size_t n, uint32_t seg_len,
                    oad_frd_t *out);

/* ---- cascades (oad_cascade.c) ---- */
oad_c oad_cascade_at(const oad_cascade_t *c, double f_hz, double rate_hz);
void oad_cascade_frd(const oad_cascade_t *c, const oad_grid_t *g, oad_frd_t *out);
/* 1 if every section's poles are strictly inside the unit circle. */
int oad_cascade_stable(const oad_cascade_t *c);

/* ---- fitting (oad_fit.c) ---- */
typedef struct {
    uint32_t sections;  /* 1..OAD_MAX_SECTIONS */
    double f_lo, f_hi;  /* band where the fit matters */
    double out_weight;  /* weight outside the band relative to 1 inside (e.g. 0.05) */
    /* limit of the gain outside in_lo..in_hi, relative to the largest target gain inside */
    double in_lo, in_hi, outside_db;
    double limit_weight; /* > 0: gain above that limit counts as error */
    /* per grid point the largest |filter - target| / |target| (0: any), NULL for none. A feedforward filter
     * changes the level at the error mic by exactly this ratio: above 1 it makes the noise louder. */
    const double *most;
    const oad_frd_t *most_of; /* the target it refers to, NULL: the one of the fit */
    double most_weight;       /* > 0: more than that counts as error */
} oad_fit_opts_t;

/* Fits a stable cascade to target (complex, relative error weighted by the band and coherence).
 * Returns the weighted RMS relative error in the band (0 = exact), or a negative value on error. */
double oad_fit(const oad_grid_t *g, const oad_frd_t *target, const oad_fit_opts_t *o, oad_cascade_t *out);
/* The same, but the gain outside in_lo..in_hi really stays within the limit, from 0.1 Hz to the Nyquist
 * frequency (the weights are chosen here). Negative also when no such fit is found. What `most` allows is a
 * goal: of several fits the one that misses it least is taken (oad_cap.c). */
double oad_fit_capped(const oad_grid_t *g, const oad_frd_t *target, const oad_fit_opts_t *o, oad_cascade_t *out);
/* Largest gain of c outside lo..hi relative to the largest inside, dB. */
double oad_outside_gain_db(const oad_grid_t *g, const oad_cascade_t *c, double lo, double hi);

/* ---- loop analysis and prediction (oad_loop.c) ---- */
typedef struct {
    double phase_margin_deg; /* smallest over the gain crossovers; 180 when |L| < 1 everywhere */
    double gain_margin_db;   /* smallest over the phase crossovers; 99 when none */
    double peak_sens_db;     /* max |1 / (1 + L)|: the largest amplification by feedback */
    int stable;              /* margins positive and no encirclement of -1 on the grid */
} oad_margins_t;

/* L = -S * FB * fb_gain (the engine subtracts nothing: err = d + S*y, y = FB(err)). */
void oad_loop_gain(const oad_grid_t *g, const oad_frd_t *s, const oad_cascade_t *fb, double fb_gain,
                   oad_frd_t *l);
void oad_margins(const oad_grid_t *g, const oad_frd_t *l, oad_margins_t *m);
/* Predicted change at the error mic with ANC on (dB per grid point; negative = quieter):
 * e/d = (1 + S*FF*ff_gain / R) / (1 + L). fb may be NULL (feedforward only), ff may be NULL. */
void oad_predict(const oad_grid_t *g, const oad_frd_t *r, const oad_frd_t *s, const oad_cascade_t *ff,
                 double ff_gain, const oad_cascade_t *fb, double fb_gain, double *db_out);
/* Complex mean of n responses, with the lowest coherence (oad_design.c). */
void oad_mean_path(const oad_frd_t *p, uint32_t n, oad_frd_t *out);
/* Worst margins over the n fittings s[] with the feedback cascade at fb_gain; *which = the fitting
 * with the smallest phase margin (oad_design.c). */
void oad_worst_margins(const oad_grid_t *g, const oad_frd_t *s, uint32_t n, const oad_cascade_t *fb,
                       double fb_gain, oad_margins_t *w, uint32_t *which);

/* ---- quantization (oad_quant.c) ---- */
typedef struct {
    double max_dev_db;  /* largest |quantized| - |double| response difference on the grid */
    int stable;         /* every quantized section stable */
    int fits_range;     /* every coefficient within the Q2.29 range */
} oad_quant_report_t;

/* Orders and scales the sections (equal peak gain per section, so no stage clips or loses
 * precision), then rounds to Q2.29. Returns 0 if usable (range, stability), -1 otherwise. */
int oad_quantize(const oad_grid_t *g, const oad_cascade_t *c, ohacp_biquad_t *out, uint8_t *n_out,
                 oad_quant_report_t *rep);

/* ---- design from measured fittings (oad_design.c) ---- */
typedef struct {
    uint32_t ff_sections, fb_sections, mus_sections; /* 0 = path not used (mus: needs fb) */
    double ff_lo, ff_hi;    /* feedforward fit band, Hz */
    double fb_lo, fb_hi;    /* feedback loop band, Hz */
    double pm_min_deg;      /* required phase margin on every fitting (e.g. 30) */
    double gm_min_db;       /* required gain margin on every fitting (e.g. 6) */
    double fb_peak_db;      /* largest in-band loop gain to aim for (e.g. 20) */
    double outside_db;      /* limit of the filter gain outside the band, relative to inside (e.g. 6) */
    double boost_db;        /* largest amplification at the error mic to aim for, 40 Hz to 10 kHz (e.g. 3) */
} oad_design_opts_t;

typedef struct {
    oad_cascade_t ff, fb, mus;
    double ff_fit_err, fb_fit_err, mus_fit_err; /* RMS relative error in the band */
    double fb_loop_peak_db;                     /* in-band loop gain reached after the margin search */
    oad_margins_t worst;                        /* worst margins over the fittings */
    uint32_t worst_fitting;                     /* fitting with the smallest phase margin */
    uint32_t fittings;
    double pred_db[OAD_MAX_FITTINGS][OAD_MAX_BINS]; /* predicted change at the error mic */
} oad_design_t;

/* r[i], s[i]: paths of fitting i (1..OAD_MAX_FITTINGS). The design target uses the mean path; the
 * margins and predictions are checked on every fitting. Returns 0, or -1 (bad input or the
 * feedback loop cannot meet the margins at any gain: then fb is empty). */
int oad_design(const oad_grid_t *g, const oad_frd_t *r, const oad_frd_t *s, uint32_t fittings,
               const oad_design_opts_t *o, oad_design_t *out);

/* Transparency: a feedforward filter that changes the level at the error mic by gain_db[i][] (open
 * ear relative to the worn earphone, per fitting i) between lo and hi. Only magnitudes are known
 * (ear simulator and earphone run on different clocks), so the phase is free and is chosen for the
 * best fit. Returns the RMS level error in dB over the band and all fittings, or negative on bad
 * input (oad_transparency.c). */
double oad_design_transparency(const oad_grid_t *g, const oad_frd_t *r, const oad_frd_t *s,
                               const double (*gain_db)[OAD_MAX_BINS], uint32_t fittings, uint32_t sections,
                               double lo, double hi, double outside_db, oad_cascade_t *out);

/* ---- engine parameters (oad_params.c) ---- */
#define OAD_MAX_LEVELS 8u

typedef struct {
    char name[24];
    double ff_gain, fb_gain; /* 0..1 */
} oad_level_t;

typedef struct {
    ohacp_anc_params_t p;
    double max_dev_db;                              /* largest quantization deviation of a filter */
    oad_margins_t worst;                            /* feedback margins at the gain of this level */
    uint32_t worst_fitting;
    double pred_db[OAD_MAX_FITTINGS][OAD_MAX_BINS]; /* computed from the quantized parameters */
} oad_params_t;

/* Quantizes the filters (NULL or empty = path off; mus only with fb) with the gains of a level and
 * the output limit (1..32767) into engine parameters, and predicts with exactly those numbers.
 * Returns 0; -1 if they do not fit the engine format or a feedback margin is missed (o->pm_min_deg,
 * o->gm_min_db): then nothing may be exported. */
int oad_params_build(const oad_grid_t *g, const oad_frd_t *r, const oad_frd_t *s, uint32_t fittings,
                     const oad_cascade_t *ff, const oad_cascade_t *fb, const oad_cascade_t *mus,
                     const oad_level_t *level, int16_t out_limit, const oad_design_opts_t *o, oad_params_t *out);

typedef struct {
    double mean_db;      /* mean change over the band */
    double max_db, max_hz; /* largest amplification anywhere on the grid (0 if none) */
} oad_band_stats_t;
void oad_band_stats(const oad_grid_t *g, const double *db, double lo, double hi, oad_band_stats_t *out);

#endif /* OAD_H */
