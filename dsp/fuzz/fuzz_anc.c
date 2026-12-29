/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Fuzz target: the OpenANC engine with arbitrary parameters and signals (run with UBSan: no
 * overflow in the fixed-point paths, the output never exceeds its limit). */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "ohacp/ohacp_anc.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static ohacp_anc_t a;
    ohacp_anc_params_t p;
    size_t i, need = sizeof p;
    if (size < need + 6u) {
        return 0;
    }
    memcpy(&p, data, sizeof p);
    p.nff %= OHACP_ANC_BIQUADS + 2u; /* also more than the engine has */
    p.nfb %= OHACP_ANC_BIQUADS + 2u;
    p.nmus %= OHACP_ANC_BIQUADS + 2u;
    ohacp_anc_init(&a, 8000u + (uint32_t)data[0] * 1000u);
    ohacp_anc_select(&a, &p);
    for (i = need; i + 6u <= size; i += 6u) {
        int16_t ref = (int16_t)(uint16_t)(data[i] | (unsigned)data[i + 1] << 8);
        int16_t err = (int16_t)(uint16_t)(data[i + 2] | (unsigned)data[i + 3] << 8);
        int16_t mus = (int16_t)(uint16_t)(data[i + 4] | (unsigned)data[i + 5] << 8);
        int16_t y = ohacp_anc_process(&a, ref, err, mus);
        int lim = p.out_limit > 0 ? p.out_limit : 1;
        if (abs((int)y) > lim) {
            abort();
        }
        if (data[i] == 0x5Au) {
            ohacp_anc_select(&a, (data[i + 1] & 1u) ? &p : NULL);
        }
    }
    return (int)ohacp_anc_status(&a);
}
