/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Bounded little-endian readers and writers (spec 1.4). A reader or writer that runs past its
 * buffer sets err and returns zeros / writes nothing, so callers check err once at the end.
 */
#ifndef OHACP_WIRE_H
#define OHACP_WIRE_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    const uint8_t *p;
    size_t len;
    size_t pos;
    int err;
} ohacp_rd_t;

typedef struct {
    uint8_t *p;
    size_t cap;
    size_t pos;
    int err;
} ohacp_wr_t;

void ohacp_rd_init(ohacp_rd_t *r, const uint8_t *p, size_t len);
uint8_t ohacp_rd_u8(ohacp_rd_t *r);
uint16_t ohacp_rd_u16(ohacp_rd_t *r);
uint32_t ohacp_rd_u32(ohacp_rd_t *r);
uint64_t ohacp_rd_u64(ohacp_rd_t *r);
/* Returns a pointer to the next n bytes and advances, or NULL (and sets err) if fewer remain. */
const uint8_t *ohacp_rd_bytes(ohacp_rd_t *r, size_t n);
size_t ohacp_rd_remaining(const ohacp_rd_t *r);

void ohacp_wr_init(ohacp_wr_t *w, uint8_t *p, size_t cap);
void ohacp_wr_u8(ohacp_wr_t *w, uint8_t v);
void ohacp_wr_u16(ohacp_wr_t *w, uint16_t v);
void ohacp_wr_u32(ohacp_wr_t *w, uint32_t v);
void ohacp_wr_u64(ohacp_wr_t *w, uint64_t v);
void ohacp_wr_bytes(ohacp_wr_t *w, const void *src, size_t n);

/* Direct little-endian access to fixed offsets. */
uint16_t ohacp_get_u16(const uint8_t *p);
uint32_t ohacp_get_u32(const uint8_t *p);
void ohacp_put_u16(uint8_t *p, uint16_t v);
void ohacp_put_u32(uint8_t *p, uint32_t v);

#endif /* OHACP_WIRE_H */
