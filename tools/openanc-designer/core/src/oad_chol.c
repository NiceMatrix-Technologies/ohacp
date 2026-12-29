/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Small dense solver of the fit. */
#include <math.h>

#include "oad_priv.h"

int oad_cholesky_solve(double *a, double *b, uint32_t n)
{
    uint32_t i, j, k;
    for (j = 0; j < n; j++) {
        double d = a[j * n + j];
        for (k = 0; k < j; k++) {
            d -= a[j * n + k] * a[j * n + k];
        }
        if (d <= 0.0) {
            return -1;
        }
        a[j * n + j] = sqrt(d);
        for (i = j + 1u; i < n; i++) {
            double s = a[i * n + j];
            for (k = 0; k < j; k++) {
                s -= a[i * n + k] * a[j * n + k];
            }
            a[i * n + j] = s / a[j * n + j];
        }
    }
    for (i = 0; i < n; i++) {
        double s = b[i];
        for (k = 0; k < i; k++) {
            s -= a[i * n + k] * b[k];
        }
        b[i] = s / a[i * n + i];
    }
    for (i = n; i-- > 0u;) {
        double s = b[i];
        for (k = i + 1u; k < n; k++) {
            s -= a[k * n + i] * b[k];
        }
        b[i] = s / a[i * n + i];
    }
    return 0;
}
