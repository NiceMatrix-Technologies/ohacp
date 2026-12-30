/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Internal to the core. */
#ifndef OAD_PRIV_H
#define OAD_PRIV_H

#include <stdint.h>
#include <stdio.h>

#include "oad_io.h"

/* Solves A x = b for symmetric positive definite A (n x n, row-major, overwritten) by Cholesky; x in
 * b. Returns 0, or -1 if A is not positive definite. */
int oad_cholesky_solve(double *a, double *b, uint32_t n);

/* In-place radix-2 complex FFT, n a power of two (oad_tf.c). */
void oad_fft(oad_c *a, uint32_t n);

/* Power of a recording per bin of a Fourier transform, averaged over stretches (oad_spectrum.c). The bins of
 * a signal add up to its mean square. */
typedef struct {
    uint32_t bins;
    double width_hz;
    double *power;
} oad_spectrum_t;
/* seg: a power of two; longer ones resolve low frequencies better. Returns 0, or -1 (too short, no memory). */
int oad_spectrum_make(oad_spectrum_t *s, const double *x, size_t n, double rate_hz, uint32_t seg);
/* Power from lo to hi; bins at the edges count in part. */
double oad_spectrum_band(const oad_spectrum_t *s, double lo, double hi);
void oad_spectrum_free(oad_spectrum_t *s);

/* The path from channel 1 to channel 2 of a recording, on a grid of its own (oad_path.c). */
int oad_path_estimate(const char *wav, oad_grid_t *g, oad_frd_t *h, double *seconds, char err[OAD_ERR_MAX]);
/* Between 100 Hz and 1 kHz (oad_path.c). */
double oad_lowest_coherence(const oad_grid_t *g, const oad_frd_t *h);
/* -1 with err when the file is there already: measurements are never overwritten (oad_path.c). */
int oad_new_file(const char *path, char err[OAD_ERR_MAX]);

/* Largest |h| between lo and hi (oad_cap.c). */
double oad_band_peak(const oad_grid_t *g, const oad_frd_t *h, double lo, double hi);

/* Ends the line where a comment starts: '#' at the beginning or after white space (oad_ini.c). */
void oad_ini_cut_comment(char *s);
/* Removes white space at both ends, in place (oad_ini.c). */
char *oad_ini_trim(char *s);
/* Reads exactly count finite numbers and nothing else. Returns 0 or -1. */
int oad_ini_numbers(const char *s, double *v, unsigned count);

/* Writes the message and returns -1 (oad_project.c). */
int oad_fail(char err[OAD_ERR_MAX], const char *fmt, ...);

/* project.ini as written, before it is checked as a whole (oad_project_keys.c). */
typedef struct {
    double rate, grid_lo, grid_hi, grid_n;
    double ff_n, fb_n, mus_n, tr_n;
    double ff[2], fb[2], tr[2];
    double pm, gm, peak, outside, limit;
    double pass_reduction, pass_boost, pass_noise;
} oad_project_raw_t;

/* Reads every line. Returns 0, or -1 with err. */
int oad_project_read(FILE *fp, oad_project_t *p, oad_project_raw_t *r, char err[OAD_ERR_MAX]);

#endif /* OAD_PRIV_H */
