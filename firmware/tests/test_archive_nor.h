/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* RAM NOR simulator shared by test_archive.c and test_archive_power.c: enforces 1->0
 * programming and erase-to-0xFF, and can cut a prog() mid-write after a given byte budget
 * to drive the power-cut tests. */
#ifndef TEST_ARCHIVE_NOR_H
#define TEST_ARCHIVE_NOR_H

#include <string.h>

#include "ohacp/ohacp_archive.h"

#define TEST_ARCHIVE_SECTORS 8u
#define TEST_ARCHIVE_SECTOR_SIZE 256u
#define TEST_ARCHIVE_PROG_UNIT 4u

typedef struct {
    uint8_t mem[TEST_ARCHIVE_SECTORS * TEST_ARCHIVE_SECTOR_SIZE];
    int done;     /* set once a prog() has been cut mid-write by the byte budget */
    long budget;  /* bytes left to program across all prog() calls; -1 = unlimited */
} test_archive_nor_t;

extern test_archive_nor_t g_nor;

static inline int test_nor_read(void *u, uint32_t addr, uint8_t *buf, uint16_t n)
{
    test_archive_nor_t *nor = (test_archive_nor_t *)u;
    memcpy(buf, nor->mem + addr, n);
    return 0;
}

static inline int test_nor_prog(void *u, uint32_t addr, const uint8_t *data, uint16_t n)
{
    test_archive_nor_t *nor = (test_archive_nor_t *)u;
    uint16_t i;
    if (addr % TEST_ARCHIVE_PROG_UNIT != 0u || n % TEST_ARCHIVE_PROG_UNIT != 0u) {
        return -1;
    }
    for (i = 0u; i < n; i++) {
        if (nor->budget == 0) {
            nor->done = 1; /* power cut mid chunk: the rest of this prog() never lands */
            return -1;
        }
        /* only clears bits; like a real chip it does not report cells that were not erased */
        nor->mem[addr + i] = (uint8_t)(nor->mem[addr + i] & data[i]);
        if (nor->budget > 0) {
            nor->budget--;
        }
    }
    return 0;
}

static inline int test_nor_erase(void *u, uint16_t sector)
{
    test_archive_nor_t *nor = (test_archive_nor_t *)u;
    memset(nor->mem + (uint32_t)sector * TEST_ARCHIVE_SECTOR_SIZE, 0xFF,
           TEST_ARCHIVE_SECTOR_SIZE);
    return 0;
}

static inline ohacp_archive_port_t test_archive_port(void)
{
    ohacp_archive_port_t p;
    p.read = test_nor_read;
    p.prog = test_nor_prog;
    p.erase = test_nor_erase;
    p.user = &g_nor;
    return p;
}

static inline ohacp_archive_geom_t test_archive_geom(void)
{
    ohacp_archive_geom_t g;
    g.sector_count = TEST_ARCHIVE_SECTORS;
    g.sector_size = TEST_ARCHIVE_SECTOR_SIZE;
    g.prog_unit = TEST_ARCHIVE_PROG_UNIT;
    return g;
}

static inline void test_archive_reset_nor(void)
{
    memset(&g_nor, 0xFF, sizeof g_nor.mem);
    g_nor.done = 0;
    g_nor.budget = -1;
}

/* Mounts a, begins a recording with one FRAME and a STOP, tagged with `tag` in the first byte
 * of its META and FRAME payloads. Returns the new recording_id, or 0 if anything failed (e.g.
 * a power cut, when g_nor.budget is bounded). */
static inline uint32_t test_archive_write_small_recording(ohacp_archive_t *a, uint8_t tag)
{
    ohacp_archive_port_t p = test_archive_port();
    ohacp_archive_geom_t gm = test_archive_geom();
    ohacp_arec_t rec;
    uint8_t meta[4] = {tag, 1, 2, 3};
    uint8_t frame[8] = {tag, 0, 0, 0, 0, 0, 0, 0};
    uint32_t id;
    if (ohacp_archive_mount(a, &p, &gm) != 0) {
        return 0u;
    }
    id = ohacp_archive_begin(a, meta, sizeof meta);
    if (id == 0u) {
        return 0u;
    }
    rec.type = OHACP_AREC_FRAME;
    rec.track = 0u;
    rec.aux = 0u;
    rec.len = sizeof frame;
    rec.seq = 0u;
    if (ohacp_archive_append(a, id, &rec, frame) != 0) {
        return 0u;
    }
    rec.type = OHACP_AREC_STOP;
    rec.len = 0u;
    rec.seq = 1u;
    if (ohacp_archive_append(a, id, &rec, NULL) != 0) {
        return 0u;
    }
    return id;
}

#endif /* TEST_ARCHIVE_NOR_H */
