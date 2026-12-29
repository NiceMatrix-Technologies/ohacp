/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Hard check of OpenANC parameters (ohacp_anc.h). Exact integer arithmetic, so the design tool and
 * the earphone always agree. It rules out parameters that amplify without bound by themselves; it
 * cannot know the acoustic path, so it does not replace the margins and the measurement.
 */
#include <stddef.h>

#include "ohacp/ohacp_anc.h"

#define ONE_Q29 536870912 /* 1.0 */

/* Both poles strictly inside the unit circle: |a2| < 1 and |a1| < 1 + a2. */
static int stable(const ohacp_biquad_t *c, uint8_t n)
{
    uint8_t i;
    for (i = 0; i < n; i++) {
        int64_t a1 = c[i].a1, a2 = c[i].a2;
        if (a2 >= ONE_Q29 || a2 <= -ONE_Q29 || a1 >= ONE_Q29 + a2 || a1 <= -(ONE_Q29 + a2)) {
            return 0;
        }
    }
    return 1;
}

int ohacp_anc_params_ok(const ohacp_anc_params_t *p, int16_t max_out_limit)
{
    if (p == NULL || p->nff > OHACP_ANC_BIQUADS || p->nfb > OHACP_ANC_BIQUADS || p->nmus > OHACP_ANC_BIQUADS) {
        return 0;
    }
    if (p->ff_gain < 0 || p->fb_gain < 0 || p->out_limit <= 0 || p->out_limit > max_out_limit) {
        return 0;
    }
    return stable(p->ff, p->nff) && stable(p->fb, p->nfb) && stable(p->mus, p->nmus);
}
