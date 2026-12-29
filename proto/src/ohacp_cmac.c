/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* AES-CMAC (RFC 4493). */
#include "ohacp/ohacp_crypto.h"

#include <string.h>

static void xor16(uint8_t *dst, const uint8_t *src)
{
    unsigned i;
    for (i = 0; i < 16; i++) {
        dst[i] ^= src[i];
    }
}

static void double_block(uint8_t b[16])
{
    uint8_t carry = (uint8_t)(b[0] & 0x80u);
    unsigned i;
    for (i = 0; i < 15; i++) {
        b[i] = (uint8_t)((uint8_t)(b[i] << 1) | (b[i + 1] >> 7));
    }
    b[15] = (uint8_t)(b[15] << 1);
    if (carry) {
        b[15] ^= 0x87u;
    }
}

void ohacp_cmac_init(ohacp_cmac_t *c, const ohacp_aes128_t *aes)
{
    c->aes = aes;
    memset(c->x, 0, sizeof c->x);
    c->n = 0;
}

void ohacp_cmac_update(ohacp_cmac_t *c, const void *data, size_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    while (len > 0u) {
        size_t take;
        if (c->n == 16u) { /* a full block is only processed once more data follows */
            xor16(c->x, c->buf);
            ohacp_aes128_encrypt(c->aes, c->x, c->x);
            c->n = 0;
        }
        take = 16u - c->n;
        if (take > len) {
            take = len;
        }
        memcpy(c->buf + c->n, p, take);
        c->n = (uint8_t)(c->n + take);
        p += take;
        len -= take;
    }
}

void ohacp_cmac_final(ohacp_cmac_t *c, uint8_t mac[16])
{
    uint8_t k[16];
    memset(k, 0, sizeof k);
    ohacp_aes128_encrypt(c->aes, k, k);
    double_block(k); /* K1 */
    if (c->n == 16u) {
        xor16(c->buf, k);
    } else {
        double_block(k); /* K2 */
        c->buf[c->n] = 0x80u;
        memset(c->buf + c->n + 1, 0, (size_t)(15u - c->n));
        xor16(c->buf, k);
    }
    xor16(c->x, c->buf);
    ohacp_aes128_encrypt(c->aes, c->x, mac);
    memset(k, 0, sizeof k);
}

int ohacp_ct_equal(const uint8_t *a, const uint8_t *b, size_t n)
{
    uint8_t d = 0;
    size_t i;
    for (i = 0; i < n; i++) {
        d = (uint8_t)(d | (a[i] ^ b[i]));
    }
    return d == 0u;
}
