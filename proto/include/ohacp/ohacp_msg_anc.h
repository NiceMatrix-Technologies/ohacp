/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* ANC debugging (spec 3.13, development firmware only): bodies of ANC_MEASURE and ANC_LOAD. */
#ifndef OHACP_MSG_ANC_H
#define OHACP_MSG_ANC_H

#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_wire.h"

#define OHACP_ANC_MEASURE_LEN  16u
#define OHACP_ANC_LOAD_HDR     4u
#define OHACP_ANC_LOAD_MIN     32u  /* smallest parameter block, with its signature */
#define OHACP_ANC_LOAD_MAX     392u

typedef struct {
    uint8_t stimulus;     /* OHACP_STIMULUS_* */
    uint8_t flags;        /* OHACP_MEASUREFLAG_* */
    uint8_t repeats;
    uint16_t duration_ms;
    uint16_t pause_ms;
    uint16_t start_hz;
    uint16_t amplitude;
    uint32_t growth;
} ohacp_anc_measure_t;

typedef struct {
    uint16_t offset, total;
    const uint8_t *data; /* points into the body */
    size_t len;
} ohacp_anc_load_t;

/* OHACP_OK, or OHACP_E_MALFORMED when it is too short (longer bodies are accepted). */
int ohacp_anc_measure_read(const uint8_t *body, size_t len, ohacp_anc_measure_t *out);
void ohacp_anc_measure_write(ohacp_wr_t *w, const ohacp_anc_measure_t *in);
/* 1 if the values are within the limits of the spec for this sample rate. */
int ohacp_anc_measure_ok(const ohacp_anc_measure_t *m, uint32_t rate_hz);

/* OHACP_E_MALFORMED also when the piece does not lie within a block of a possible length. */
int ohacp_anc_load_read(const uint8_t *body, size_t len, ohacp_anc_load_t *out);
void ohacp_anc_load_write(ohacp_wr_t *w, const ohacp_anc_load_t *in);

#endif /* OHACP_MSG_ANC_H */
