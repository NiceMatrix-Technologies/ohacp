/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* SHA-256 (FIPS 180-4): identifies the measurements a design was made from. */
#include <stdio.h>
#include <string.h>

#include "oad_io.h"
#include "oad_os.h"

static const uint32_t K[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};

static uint32_t rotr(uint32_t v, unsigned n)
{
    return (v >> n) | (v << (32u - n));
}

static void block(uint32_t h[8], const uint8_t *p)
{
    uint32_t w[64], v[8];
    unsigned i;
    for (i = 0; i < 16u; i++) {
        w[i] = (uint32_t)p[4u * i] << 24 | (uint32_t)p[4u * i + 1u] << 16 | (uint32_t)p[4u * i + 2u] << 8 |
               (uint32_t)p[4u * i + 3u];
    }
    for (; i < 64u; i++) {
        uint32_t a = w[i - 15u], b = w[i - 2u];
        w[i] = w[i - 16u] + (rotr(a, 7) ^ rotr(a, 18) ^ (a >> 3)) + w[i - 7u] +
               (rotr(b, 17) ^ rotr(b, 19) ^ (b >> 10));
    }
    memcpy(v, h, sizeof v);
    for (i = 0; i < 64u; i++) {
        uint32_t t1 = v[7] + (rotr(v[4], 6) ^ rotr(v[4], 11) ^ rotr(v[4], 25)) +
                      ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
        uint32_t t2 = (rotr(v[0], 2) ^ rotr(v[0], 13) ^ rotr(v[0], 22)) +
                      ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        memmove(v + 1, v, 7u * sizeof v[0]);
        v[4] += t1;
        v[0] = t1 + t2;
    }
    for (i = 0; i < 8u; i++) {
        h[i] += v[i];
    }
}

void oad_sha256_init(oad_sha256_t *s)
{
    static const uint32_t h0[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                                   0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
    memset(s, 0, sizeof *s);
    memcpy(s->h, h0, sizeof h0);
}

void oad_sha256_add(oad_sha256_t *s, const void *data, size_t n)
{
    const uint8_t *p = (const uint8_t *)data;
    while (n > 0u) {
        size_t at = (size_t)(s->len % 64u), take = 64u - at < n ? 64u - at : n;
        memcpy(s->buf + at, p, take);
        s->len += take;
        p += take;
        n -= take;
        if (at + take == 64u) {
            block(s->h, s->buf);
        }
    }
}

void oad_sha256_hex(oad_sha256_t *s, char hex[65])
{
    static const uint8_t pad[64] = {0x80u};
    uint64_t bits = s->len * 8u;
    uint8_t len[8];
    unsigned i;
    for (i = 0; i < 8u; i++) {
        len[i] = (uint8_t)(bits >> (56u - 8u * i));
    }
    oad_sha256_add(s, pad, (size_t)(1u + (119u - s->len % 64u) % 64u));
    oad_sha256_add(s, len, sizeof len);
    for (i = 0; i < 8u; i++) {
        (void)snprintf(hex + 8u * i, 9u, "%08x", (unsigned)s->h[i]);
    }
}

int oad_sha256_file(const char *path, char hex[65])
{
    oad_sha256_t s;
    uint8_t buf[4096];
    size_t n;
    int bad;
    FILE *fp = oad_fopen(path, "rb");
    if (fp == NULL) {
        return -1;
    }
    oad_sha256_init(&s);
    while ((n = fread(buf, 1u, sizeof buf, fp)) > 0u) {
        oad_sha256_add(&s, buf, n);
    }
    bad = ferror(fp);
    fclose(fp);
    if (bad) {
        return -1;
    }
    oad_sha256_hex(&s, hex);
    return 0;
}
