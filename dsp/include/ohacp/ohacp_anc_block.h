/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Parameter block of ANC_LOAD (spec 3.13): OpenANC parameters as bytes. Written by the design tool,
 * read by development firmware. The 16-byte signature that follows it on the wire is the caller's.
 */
#ifndef OHACP_ANC_BLOCK_H
#define OHACP_ANC_BLOCK_H

#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_anc.h"

#define OHACP_ANC_BLOCK_HDR 16u
#define OHACP_ANC_BLOCK_MAC 16u
#define OHACP_ANC_BLOCK_MAX (OHACP_ANC_BLOCK_HDR + 3u * OHACP_ANC_BIQUADS * 20u) /* without the signature */

typedef struct {
    uint32_t design;
    uint8_t listen; /* 1 ANC, 2 transparency */
    uint8_t level;  /* from 1 */
} ohacp_anc_block_hdr_t;

/* Returns the length (without signature); 0 if a path has too many sections. */
size_t ohacp_anc_block_write(const ohacp_anc_block_hdr_t *h, const ohacp_anc_params_t *p,
                             uint8_t out[OHACP_ANC_BLOCK_MAX]);
/* 0 if the length and the section counts fit together, else -1. The values are not judged: use
 * ohacp_anc_params_ok(). */
int ohacp_anc_block_read(const uint8_t *in, size_t len, ohacp_anc_block_hdr_t *h, ohacp_anc_params_t *p);

#endif /* OHACP_ANC_BLOCK_H */
