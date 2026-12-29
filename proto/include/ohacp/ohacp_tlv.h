/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* TLV encoding (spec 3.2): [type: C(1) | number(7)] [len u8] [value]. */
#ifndef OHACP_TLV_H
#define OHACP_TLV_H

#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_wire.h"

#define OHACP_TLV_CRITICAL 0x80u
#define OHACP_TLV_NUM_MASK 0x7Fu

typedef struct {
    uint8_t num;          /* 7-bit type number */
    uint8_t critical;     /* 1 if the C flag was set */
    uint8_t len;
    const uint8_t *val;
} ohacp_tlv_t;

typedef struct {
    const uint8_t *p;
    size_t len;
    size_t pos;
} ohacp_tlv_iter_t;

void ohacp_tlv_iter_init(ohacp_tlv_iter_t *it, const uint8_t *p, size_t len);
/* Returns 1 and fills *out, 0 at the end, or OHACP_E_MALFORMED if a TLV is truncated. */
int ohacp_tlv_next(ohacp_tlv_iter_t *it, ohacp_tlv_t *out);

/*
 * Validates a whole TLV area against the type numbers the receiver understands.
 * Returns OHACP_OK, OHACP_E_MALFORMED, or OHACP_E_UNSUPPORTED with *bad_type set to the raw type
 * byte of the first unknown critical TLV (the body of an UNSUPPORTED response).
 */
int ohacp_tlv_scan(const uint8_t *p, size_t len, const uint8_t *known, size_t nknown,
                   uint8_t *bad_type);

/* Finds the first TLV with the given number; returns 1 if found, 0 if not, <0 if malformed. */
int ohacp_tlv_find(const uint8_t *p, size_t len, uint8_t num, ohacp_tlv_t *out);

void ohacp_tlv_put(ohacp_wr_t *w, uint8_t num, int critical, const void *val, uint8_t len);

#endif /* OHACP_TLV_H */
