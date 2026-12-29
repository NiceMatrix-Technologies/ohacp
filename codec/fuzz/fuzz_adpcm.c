/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Fuzz target: the phone-side ADPCM decoder on untrusted frames, and the encoder on any PCM. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ohacp/ohacp_adpcm.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static int16_t pcm[1024];
    static uint8_t frame[4 + 512];
    ohacp_adpcm_state_t st;
    size_t n = (size / 2u) & ~(size_t)1u;
    (void)ohacp_adpcm_decode(data, size, pcm, sizeof pcm / sizeof pcm[0]);
    if (n > 1024u) {
        n = 1024u;
    }
    memcpy(pcm, data, n * 2u <= size ? n * 2u : 0u);
    ohacp_adpcm_init(&st);
    if (n >= 2u) {
        (void)ohacp_adpcm_encode(&st, pcm, (uint16_t)n, frame, sizeof frame);
    }
    return 0;
}
