/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * AES-128 (encryption direction only) and AES-CMAC (RFC 4493): the only cryptographic
 * primitives OHACP uses (spec 6.1).
 *
 * Define OHACP_AES_EXTERNAL to use a hardware AES engine: the platform then provides
 * ohacp_aes128_init() and ohacp_aes128_encrypt() with the signatures below. The portable
 * implementation uses a 256-byte S-box table; it is not hardened against cache-timing attacks,
 * which do not apply to cache-less earphone MCUs.
 */
#ifndef OHACP_CRYPTO_H
#define OHACP_CRYPTO_H

#include <stddef.h>
#include <stdint.h>

#define OHACP_AES_BLOCK 16u

typedef struct {
    uint8_t rk[176]; /* expanded key (or platform key handle storage) */
} ohacp_aes128_t;

void ohacp_aes128_init(ohacp_aes128_t *ctx, const uint8_t key[16]);
void ohacp_aes128_encrypt(const ohacp_aes128_t *ctx, const uint8_t in[16], uint8_t out[16]);

/* Incremental AES-CMAC. */
typedef struct {
    const ohacp_aes128_t *aes;
    uint8_t x[16];
    uint8_t buf[16];
    uint8_t n;
} ohacp_cmac_t;

void ohacp_cmac_init(ohacp_cmac_t *c, const ohacp_aes128_t *aes);
void ohacp_cmac_update(ohacp_cmac_t *c, const void *data, size_t len);
void ohacp_cmac_final(ohacp_cmac_t *c, uint8_t mac[16]);

/* Constant-time comparison: 1 if equal. */
int ohacp_ct_equal(const uint8_t *a, const uint8_t *b, size_t n);

#endif /* OHACP_CRYPTO_H */
