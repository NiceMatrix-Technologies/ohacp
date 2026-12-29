/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp/ohacp_tlv.h"

#include "ohacp/ohacp_result.h"

void ohacp_tlv_iter_init(ohacp_tlv_iter_t *it, const uint8_t *p, size_t len)
{
    it->p = p;
    it->len = len;
    it->pos = 0;
}

int ohacp_tlv_next(ohacp_tlv_iter_t *it, ohacp_tlv_t *out)
{
    size_t rest = it->len - it->pos;
    uint8_t vlen;
    if (rest == 0u) {
        return 0;
    }
    if (rest < 2u) {
        return OHACP_E_MALFORMED;
    }
    vlen = it->p[it->pos + 1];
    if ((size_t)vlen > rest - 2u) {
        return OHACP_E_MALFORMED;
    }
    out->num = (uint8_t)(it->p[it->pos] & OHACP_TLV_NUM_MASK);
    out->critical = (uint8_t)((it->p[it->pos] & OHACP_TLV_CRITICAL) ? 1 : 0);
    out->len = vlen;
    out->val = it->p + it->pos + 2;
    it->pos += 2u + vlen;
    return 1;
}

static int is_known(uint8_t num, const uint8_t *known, size_t nknown)
{
    size_t i;
    for (i = 0; i < nknown; i++) {
        if (known[i] == num) {
            return 1;
        }
    }
    return 0;
}

int ohacp_tlv_scan(const uint8_t *p, size_t len, const uint8_t *known, size_t nknown,
                   uint8_t *bad_type)
{
    ohacp_tlv_iter_t it;
    ohacp_tlv_t t;
    int rc;
    int unsupported = 0;
    ohacp_tlv_iter_init(&it, p, len);
    while ((rc = ohacp_tlv_next(&it, &t)) == 1) {
        if (t.critical && !unsupported && !is_known(t.num, known, nknown)) {
            *bad_type = (uint8_t)(t.num | OHACP_TLV_CRITICAL);
            unsupported = 1;
        }
    }
    if (rc < 0) {
        return OHACP_E_MALFORMED;
    }
    return unsupported ? OHACP_E_UNSUPPORTED : OHACP_OK;
}

int ohacp_tlv_find(const uint8_t *p, size_t len, uint8_t num, ohacp_tlv_t *out)
{
    ohacp_tlv_iter_t it;
    int rc;
    ohacp_tlv_iter_init(&it, p, len);
    while ((rc = ohacp_tlv_next(&it, out)) == 1) {
        if (out->num == num) {
            return 1;
        }
    }
    return rc;
}

void ohacp_tlv_put(ohacp_wr_t *w, uint8_t num, int critical, const void *val, uint8_t len)
{
    ohacp_wr_u8(w, (uint8_t)((num & OHACP_TLV_NUM_MASK) | (critical ? OHACP_TLV_CRITICAL : 0u)));
    ohacp_wr_u8(w, len);
    ohacp_wr_bytes(w, val, len);
}
