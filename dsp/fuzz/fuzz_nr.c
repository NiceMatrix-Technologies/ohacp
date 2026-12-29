/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Fuzz target: the noise suppressor on arbitrary audio (run with UBSan: no overflow in the
 * fixed-point paths). Byte 0 picks the rate, attenuation, block size and an overrun; the rest is
 * 16-bit PCM, played twice so the estimates leave warm-up. */
#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_nr.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static ohacp_nr_t st;
    static int16_t pcm[4096], out[4096];
    size_t n, i, pass, block;
    if (size < 3u) {
        return 0;
    }
    n = (size - 1u) / 2u > 4096u ? 4096u : (size - 1u) / 2u;
    for (i = 0; i < n; i++) {
        pcm[i] = (int16_t)(uint16_t)(data[1u + 2u * i] | (unsigned)data[2u + 2u * i] << 8);
    }
    (void)ohacp_nr_init(&st, (data[0] & 1u) ? 16000u : 8000u, (data[0] >> 1) & 31u);
    block = 1u + (size_t)(data[0] >> 3) * 13u;
    for (pass = 0; pass < 8u; pass++) {
        for (i = 0; i < n; i += block) {
            ohacp_nr_process(&st, pcm + i, out + i, n - i < block ? n - i : block);
        }
        if (pass == 6u && (data[0] & 0x80u)) {
            ohacp_nr_overrun(&st);
        }
    }
    return (int)ohacp_nr_status(&st) + out[0] * 0;
}
