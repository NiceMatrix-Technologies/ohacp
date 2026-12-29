/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Fuzz target: the phone-side CVSD decoder on untrusted bitstreams (any bytes are valid CVSD;
 * 64 bytes cover every path, longer inputs only cost time). */
#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_cvsd.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static int16_t pcm[64];
    ohacp_cvsd_t s;
    ohacp_cvsd_reset(&s);
    ohacp_cvsd_decode(&s, data, size < 64u ? size : 64u, pcm);
    return 0;
}
