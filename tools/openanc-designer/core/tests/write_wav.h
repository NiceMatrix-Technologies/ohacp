/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Writes recordings for the tests. */
#ifndef WRITE_WAV_H
#define WRITE_WAV_H

#include <stddef.h>

/* 32 bit float, 48 kHz: one channel, or two when y is not NULL. */
void test_write_wav(const char *path, const double *x, const double *y, size_t n);
/* White noise, the same for the same seed; mean square power. */
void test_noise(double *x, size_t n, double power, unsigned seed);

#endif /* WRITE_WAV_H */
