/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* The real OpenANC engine (dsp/) in closed loop with the synthetic earphone (plant.h). */
#ifndef OAD_TEST_LOOP_H
#define OAD_TEST_LOOP_H

#include "oad.h"

/* Checks that with parameters p on fitting k the level at the error mic changes as predicted
 * (pred_db, on g; within 2 dB from 100 Hz to 1 kHz) and that no protection trips, with a strong
 * 8 Hz rumble in the noise. */
void loop_check(const oad_grid_t *g, const ohacp_anc_params_t *p, uint32_t k, const double *pred_db,
                const char *what);

#endif /* OAD_TEST_LOOP_H */
