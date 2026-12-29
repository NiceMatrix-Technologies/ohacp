/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Synthetic earphone for the Designer tests (48 kHz): every path is a pure delay times a short
 * biquad cascade, so its exact response is known and it can also run sample by sample.
 * Made-up shapes for checking the tool's mechanics, not a model of any real earphone.
 */
#ifndef OAD_TEST_PLANT_H
#define OAD_TEST_PLANT_H

#include "oad.h"

#define PLANT_RATE 48000.0
#define PLANT_FITTINGS 5u

typedef struct {
    uint32_t delay;
    oad_cascade_t c;
} path_t;

typedef struct {
    double x[64];      /* delay line */
    uint32_t pos;
    double s[OAD_MAX_SECTIONS][4]; /* x1 x2 y1 y2 per section */
} path_state_t;

oad_biquad_t plant_lp(double f, double q);
oad_biquad_t plant_hp(double f, double q);
oad_biquad_t plant_peak(double f, double q, double db);
void plant_frd(const path_t *p, const oad_grid_t *g, oad_frd_t *out);
double plant_step(const path_t *p, path_state_t *st, double in);

/* Fitting k (0..4; the fourth leaks much) of the test earphone: R = error/reference for outside noise, S = speaker to
 * error mic. Leakier fittings lose bass on S. */
void plant_fitting(uint32_t k, path_t *pref, path_t *perr, path_t *s);

#endif /* OAD_TEST_PLANT_H */
