/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Byte ring for the audio queue: variable-length records may wrap around the end. Offsets are
 * logical (0 = oldest byte). No locking here; the device core serialises access.
 */
#ifndef OHACP_RING_H
#define OHACP_RING_H

#include <stdint.h>

typedef struct {
    uint8_t *buf;
    uint16_t cap;
    uint16_t head;  /* physical index of the oldest byte */
    uint16_t used;
} ohacp_ring_t;

void ohacp_ring_init(ohacp_ring_t *r, uint8_t *buf, uint16_t cap);
uint16_t ohacp_ring_free(const ohacp_ring_t *r);
/* Appends n bytes; the caller checked ohacp_ring_free() >= n. */
void ohacp_ring_put(ohacp_ring_t *r, const void *src, uint16_t n);
/* Copies n bytes starting at logical offset off. */
void ohacp_ring_get(const ohacp_ring_t *r, uint16_t off, void *dst, uint16_t n);
/* Overwrites n bytes at logical offset off. */
void ohacp_ring_set(ohacp_ring_t *r, uint16_t off, const void *src, uint16_t n);
/* Removes the n oldest bytes. */
void ohacp_ring_pop(ohacp_ring_t *r, uint16_t n);
void ohacp_ring_clear(ohacp_ring_t *r);

#endif /* OHACP_RING_H */
