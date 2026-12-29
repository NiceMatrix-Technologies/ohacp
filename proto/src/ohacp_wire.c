/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp/ohacp_wire.h"

#include <string.h>

void ohacp_rd_init(ohacp_rd_t *r, const uint8_t *p, size_t len)
{
    r->p = p;
    r->len = len;
    r->pos = 0;
    r->err = 0;
}

const uint8_t *ohacp_rd_bytes(ohacp_rd_t *r, size_t n)
{
    const uint8_t *at;
    if (r->err || n > r->len - r->pos) {
        r->err = 1;
        return NULL;
    }
    at = r->p + r->pos;
    r->pos += n;
    return at;
}

size_t ohacp_rd_remaining(const ohacp_rd_t *r)
{
    return r->err ? 0u : r->len - r->pos;
}

uint8_t ohacp_rd_u8(ohacp_rd_t *r)
{
    const uint8_t *b = ohacp_rd_bytes(r, 1);
    return b ? b[0] : 0u;
}

uint16_t ohacp_rd_u16(ohacp_rd_t *r)
{
    const uint8_t *b = ohacp_rd_bytes(r, 2);
    return b ? ohacp_get_u16(b) : 0u;
}

uint32_t ohacp_rd_u32(ohacp_rd_t *r)
{
    const uint8_t *b = ohacp_rd_bytes(r, 4);
    return b ? ohacp_get_u32(b) : 0u;
}

uint64_t ohacp_rd_u64(ohacp_rd_t *r)
{
    const uint8_t *b = ohacp_rd_bytes(r, 8);
    if (!b) {
        return 0u;
    }
    return (uint64_t)ohacp_get_u32(b) | ((uint64_t)ohacp_get_u32(b + 4) << 32);
}

void ohacp_wr_init(ohacp_wr_t *w, uint8_t *p, size_t cap)
{
    w->p = p;
    w->cap = cap;
    w->pos = 0;
    w->err = 0;
}

void ohacp_wr_bytes(ohacp_wr_t *w, const void *src, size_t n)
{
    if (w->err || n > w->cap - w->pos) {
        w->err = 1;
        return;
    }
    if (n > 0u) {
        memcpy(w->p + w->pos, src, n);
    }
    w->pos += n;
}

void ohacp_wr_u8(ohacp_wr_t *w, uint8_t v)
{
    ohacp_wr_bytes(w, &v, 1);
}

void ohacp_wr_u16(ohacp_wr_t *w, uint16_t v)
{
    uint8_t b[2];
    ohacp_put_u16(b, v);
    ohacp_wr_bytes(w, b, sizeof b);
}

void ohacp_wr_u32(ohacp_wr_t *w, uint32_t v)
{
    uint8_t b[4];
    ohacp_put_u32(b, v);
    ohacp_wr_bytes(w, b, sizeof b);
}

void ohacp_wr_u64(ohacp_wr_t *w, uint64_t v)
{
    ohacp_wr_u32(w, (uint32_t)(v & 0xFFFFFFFFu));
    ohacp_wr_u32(w, (uint32_t)(v >> 32));
}

uint16_t ohacp_get_u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

uint32_t ohacp_get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

void ohacp_put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

void ohacp_put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)(v >> 24);
}
