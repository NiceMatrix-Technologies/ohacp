/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp/ohacp_ring.h"

#include <string.h>

void ohacp_ring_init(ohacp_ring_t *r, uint8_t *buf, uint16_t cap)
{
    r->buf = buf;
    r->cap = cap;
    r->head = 0;
    r->used = 0;
}

uint16_t ohacp_ring_free(const ohacp_ring_t *r)
{
    return (uint16_t)(r->cap - r->used);
}

static uint16_t phys(const ohacp_ring_t *r, uint16_t off)
{
    uint32_t p = (uint32_t)r->head + off;
    return (uint16_t)(p >= r->cap ? p - r->cap : p);
}

/* Copies between the ring at physical index p and a linear buffer, handling the wrap. */
static void copy(const ohacp_ring_t *r, uint16_t p, uint8_t *lin, uint16_t n, int to_ring)
{
    uint16_t first = (uint16_t)(r->cap - p);
    if (first > n) {
        first = n;
    }
    if (to_ring) {
        memcpy(r->buf + p, lin, first);
        memcpy(r->buf, lin + first, (size_t)(n - first));
    } else {
        memcpy(lin, r->buf + p, first);
        memcpy(lin + first, r->buf, (size_t)(n - first));
    }
}

void ohacp_ring_put(ohacp_ring_t *r, const void *src, uint16_t n)
{
    copy(r, phys(r, r->used), (uint8_t *)(uintptr_t)src, n, 1);
    r->used = (uint16_t)(r->used + n);
}

void ohacp_ring_get(const ohacp_ring_t *r, uint16_t off, void *dst, uint16_t n)
{
    copy(r, phys(r, off), (uint8_t *)dst, n, 0);
}

void ohacp_ring_set(ohacp_ring_t *r, uint16_t off, const void *src, uint16_t n)
{
    copy(r, phys(r, off), (uint8_t *)(uintptr_t)src, n, 1);
}

void ohacp_ring_pop(ohacp_ring_t *r, uint16_t n)
{
    r->head = phys(r, n);
    r->used = (uint16_t)(r->used - n);
    if (r->used == 0u) {
        r->head = 0;
    }
}

void ohacp_ring_clear(ohacp_ring_t *r)
{
    r->head = 0;
    r->used = 0;
}
