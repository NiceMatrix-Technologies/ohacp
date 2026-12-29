/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Noise control (spec 3.10): the 4-byte noise state of GET_NOISE_CONTROL, SET_NOISE_CONTROL and
 * NOISE_STATE, the NOISE_CAP capability value, and the validation both sides use.
 */
#ifndef OHACP_MSG_NOISE_H
#define OHACP_MSG_NOISE_H

#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_wire.h"

#define OHACP_NOISE_STATE_LEN 4u
#define OHACP_NOISE_SET_LEN   3u
#define OHACP_NOISE_CAP_LEN   3u

typedef struct {
    uint8_t listen;    /* OHACP_LISTEN_* */
    uint8_t level;     /* 0 = device default, else 1..levels of the mode */
    uint8_t uplink_nr; /* 0 / 1 */
    uint8_t flags;     /* OHACP_NOISEFLAG_* (state only; 0 in SET) */
} ohacp_noise_state_t;

typedef struct {
    uint8_t modes;               /* OHACP_NOISECAP_* */
    uint8_t anc_levels;          /* 0 = a single level */
    uint8_t transparency_levels; /* 0 = a single level */
} ohacp_noise_cap_t;

/* Longer bodies are accepted (later versions may append fields). */
int ohacp_noise_state_read(const uint8_t *body, size_t len, ohacp_noise_state_t *out);
void ohacp_noise_state_write(ohacp_wr_t *w, const ohacp_noise_state_t *in);
int ohacp_noise_set_read(const uint8_t *body, size_t len, ohacp_noise_state_t *out);
void ohacp_noise_set_write(ohacp_wr_t *w, const ohacp_noise_state_t *in);

/* SET_NOISE_CONTROL check against the capabilities: OHACP_ST_OK, OHACP_ST_UNSUPPORTED (mode or
 * level not offered) or OHACP_ST_INVALID_PARAM (value out of range). */
uint8_t ohacp_noise_check(const ohacp_noise_cap_t *cap, const ohacp_noise_state_t *req);

#endif /* OHACP_MSG_NOISE_H */
