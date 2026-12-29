/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * ohacp-periph flash: a file-backed NOR flash for offline recording (ARCHIVE, ADR-0010 §7).
 * Like real NOR it only programs bits from 1 to 0 and erases whole sectors to 0xFF; the image is
 * kept in memory and written through to the file, so recordings survive an emulator restart.
 * Development aid only: it says nothing about flash timing on a real chip.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "periph.h"

#define PROG_UNIT 4u

static int write_through(periph_t *p, uint32_t addr, uint32_t n)
{
    if (p->flash_file == NULL) {
        return 0;
    }
    if (fseek(p->flash_file, (long)addr, SEEK_SET) != 0 ||
        fwrite(p->flash_mem + addr, 1, n, p->flash_file) != n || fflush(p->flash_file) != 0) {
        return -1;
    }
    return 0;
}

static int in_range(const periph_t *p, uint32_t addr, uint32_t n)
{
    return p->flash_mem != NULL && addr <= p->flash_size && n <= p->flash_size - addr;
}

int periph_flash_read(void *user, uint32_t addr, uint8_t *buf, uint16_t n)
{
    periph_t *p = user;
    if (!in_range(p, addr, n)) {
        return -1;
    }
    memcpy(buf, p->flash_mem + addr, n);
    return 0;
}

int periph_flash_prog(void *user, uint32_t addr, const uint8_t *data, uint16_t n)
{
    periph_t *p = user;
    uint16_t i;
    if (!in_range(p, addr, n) || addr % PROG_UNIT != 0u || n % PROG_UNIT != 0u ||
        addr / p->flash_sector != (addr + n - 1u) / p->flash_sector) {
        return -1;
    }
    for (i = 0; i < n; i++) {
        if ((p->flash_mem[addr + i] & data[i]) != data[i]) {
            return -1; /* NOR cannot turn a 0 back into a 1 without an erase */
        }
    }
    for (i = 0; i < n; i++) {
        p->flash_mem[addr + i] &= data[i];
    }
    return write_through(p, addr, n);
}

int periph_flash_erase(void *user, uint16_t sector)
{
    periph_t *p = user;
    uint32_t addr = (uint32_t)sector * p->flash_sector;
    if (!in_range(p, addr, p->flash_sector)) {
        return -1;
    }
    memset(p->flash_mem + addr, 0xFF, p->flash_sector);
    return write_through(p, addr, p->flash_sector);
}

int periph_flash_open(periph_t *p)
{
    uint32_t bytes = p->cfg.flash_kib * 1024u, sector = 4096u;
    size_t got = 0;
    if (p->cfg.flash_kib == 0u) {
        return 0;
    }
    while (bytes / sector > OHACP_CFG_ARCHIVE_MAX_SECTORS) {
        sector *= 2u; /* "virtual" sectors of several 4 KiB ones, as an integrator would */
    }
    if (bytes / sector < 3u) {
        return -1;
    }
    p->flash_sector = sector;
    p->flash_sectors = (uint16_t)(bytes / sector);
    p->flash_size = (uint32_t)p->flash_sectors * sector;
    if ((p->flash_mem = malloc(p->flash_size)) == NULL) {
        return -1;
    }
    memset(p->flash_mem, 0xFF, p->flash_size);
    if (p->cfg.flash_path == NULL) {
        return 0;
    }
    if ((p->flash_file = fopen(p->cfg.flash_path, "r+b")) != NULL) {
        got = fread(p->flash_mem, 1, p->flash_size, p->flash_file);
    } else if ((p->flash_file = fopen(p->cfg.flash_path, "w+b")) == NULL) {
        return -1;
    }
    if (got < p->flash_size) { /* new file, or a smaller one: the rest is erased */
        memset(p->flash_mem + got, 0xFF, p->flash_size - got);
        if (write_through(p, (uint32_t)got, (uint32_t)(p->flash_size - got)) != 0) {
            return -1;
        }
    }
    return 0;
}

void periph_flash_close(periph_t *p)
{
    if (p->flash_file != NULL) {
        (void)fclose(p->flash_file);
        p->flash_file = NULL;
    }
    free(p->flash_mem);
    p->flash_mem = NULL;
}
