/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp_archive_io.h"

#include <string.h>

#define READ_TRIES  3u
#define ERASE_TRIES 2u

uint32_t ohacp_arch_round_up(uint32_t n, uint8_t unit)
{
    uint32_t r = (uint32_t)(n % unit);
    return r == 0u ? n : n + (unit - r);
}

/* CRC-16/CCITT (polynomial 0x1021), four bits at a time: every stored byte passes through it. */
uint16_t ohacp_arch_crc16(uint16_t seed, const uint8_t *data, uint32_t len)
{
    static const uint16_t T[16] = {0x0000u, 0x1021u, 0x2042u, 0x3063u, 0x4084u, 0x50A5u,
                                   0x60C6u, 0x70E7u, 0x8108u, 0x9129u, 0xA14Au, 0xB16Bu,
                                   0xC18Cu, 0xD1ADu, 0xE1CEu, 0xF1EFu};
    uint16_t crc = seed;
    uint32_t i;
    for (i = 0u; i < len; i++) {
        crc = (uint16_t)((unsigned)crc << 4) ^ T[((unsigned)crc >> 12) ^ ((unsigned)data[i] >> 4)];
        crc = (uint16_t)((unsigned)crc << 4) ^ T[((unsigned)crc >> 12) ^ (data[i] & 0x0Fu)];
    }
    return crc;
}

int ohacp_arch_is_erased(const uint8_t *buf, uint32_t len)
{
    uint32_t i;
    for (i = 0u; i < len; i++) {
        if (buf[i] != 0xFFu) {
            return 0;
        }
    }
    return 1;
}

uint32_t ohacp_arch_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

void ohacp_arch_put_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

uint16_t ohacp_arch_head_sector(const ohacp_archive_t *a, uint32_t recording_id)
{
    uint16_t i, head = 0xFFFFu;
    uint32_t head_order = 0xFFFFFFFFu;
    for (i = 2u; i < a->geom.sector_count; i++) {
        if (a->sector_state[i] == OHACP_ARCH_USED && a->sector_id[i] == recording_id &&
            a->sector_order[i] < head_order) {
            head_order = a->sector_order[i];
            head = i;
        }
    }
    return head;
}

uint16_t ohacp_arch_next_sector(const ohacp_archive_t *a, uint32_t recording_id,
                               uint32_t after_order)
{
    uint16_t i, best = 0xFFFFu;
    uint32_t best_order = 0xFFFFFFFFu;
    for (i = 2u; i < a->geom.sector_count; i++) {
        if (a->sector_state[i] == OHACP_ARCH_USED && a->sector_id[i] == recording_id &&
            a->sector_order[i] > after_order && a->sector_order[i] < best_order) {
            best_order = a->sector_order[i];
            best = i;
        }
    }
    return best;
}

/* A failed read is repeated: giving up means skipping (or, at mount, erasing) data that may be
 * intact. */
int ohacp_arch_read(ohacp_archive_t *a, uint32_t addr, uint8_t *buf, uint16_t n)
{
    uint8_t i;
    for (i = 0u; i < READ_TRIES; i++) {
        if (a->port.read(a->port.user, addr, buf, n) == 0) {
            return 0;
        }
    }
    return -1;
}

/* 1 if the flash holds exactly data (NULL: all erased) at addr. */
static int holds(ohacp_archive_t *a, uint32_t addr, const uint8_t *data, uint32_t n)
{
    uint8_t buf[32];
    uint32_t off;
    for (off = 0u; off < n; off += sizeof buf) {
        uint32_t chunk = n - off < sizeof buf ? n - off : sizeof buf;
        if (ohacp_arch_read(a, addr + off, buf, (uint16_t)chunk) != 0 ||
            (data != NULL ? memcmp(buf, data + off, chunk) != 0
                          : !ohacp_arch_is_erased(buf, chunk))) {
            return 0;
        }
    }
    return 1;
}

int ohacp_arch_sector_blank(ohacp_archive_t *a, uint16_t sector)
{
    return holds(a, (uint32_t)sector * a->geom.sector_size, NULL, a->geom.sector_size);
}

/* Programs n bytes starting at addr, splitting into prog_unit-aligned chunks of at most
 * OHACP_CFG_ARCHIVE_PROG_MAX bytes (addr is always prog_unit-aligned by construction here), and
 * reads each chunk back: a NOR chip does not report programming cells that were not erased. */
int ohacp_arch_prog(ohacp_archive_t *a, uint32_t addr, const uint8_t *data, uint32_t n)
{
    uint32_t step = (uint32_t)OHACP_CFG_ARCHIVE_PROG_MAX -
                    (uint32_t)OHACP_CFG_ARCHIVE_PROG_MAX % a->geom.prog_unit;
    uint32_t off = 0u;
    if (step == 0u) {
        step = a->geom.prog_unit; /* n is always a multiple of prog_unit by construction */
    }
    while (off < n) {
        uint32_t chunk = n - off < step ? n - off : step;
        if (a->port.prog(a->port.user, addr + off, data + off, (uint16_t)chunk) != 0 ||
            !holds(a, addr + off, data + off, chunk)) {
            return -1;
        }
        off += chunk;
    }
    return 0;
}

int ohacp_arch_erase(ohacp_archive_t *a, uint16_t sector)
{
    uint8_t i;
    for (i = 0u; i < ERASE_TRIES; i++) {
        if (a->port.erase(a->port.user, sector) == 0 && ohacp_arch_sector_blank(a, sector)) {
            return 0;
        }
    }
    return -1;
}

#define SB_MAGIC 0xB5u
#define SB_TRIES 2u

static uint32_t sb_addr(uint8_t which)
{
    return which == 0u ? 0u : 1u;
}

static int sb_write_entry(ohacp_archive_t *a, uint8_t which, uint32_t off, uint16_t gen,
                         uint32_t next_id, uint32_t next_order)
{
    uint8_t e[32]; /* OHACP_ARCH_SB_ENT (17) padded up to a multiple of prog_unit (<= 32) */
    uint16_t crc;
    memset(e, 0xFFu, sizeof e);
    e[0] = SB_MAGIC;
    e[1] = (uint8_t)gen;
    e[2] = (uint8_t)(gen >> 8);
    ohacp_arch_put_le32(e + 3, next_id);
    ohacp_arch_put_le32(e + 7, next_order);
    ohacp_arch_put_le32(e + 11, a->lost);
    crc = ohacp_arch_crc16(OHACP_ARCH_CRC_INIT, e, 15u);
    e[15] = (uint8_t)crc;
    e[16] = (uint8_t)(crc >> 8);
    return ohacp_arch_prog(a, sb_addr(which) * a->geom.sector_size + off, e,
                           a->sb_entry_size);
}

int ohacp_arch_sb_persist(ohacp_archive_t *a)
{
    uint16_t gen = (uint16_t)(a->sb_gen + 1u);
    uint8_t i, other = (uint8_t)(1u - a->sb_active);
    /* An entry that does not read back is skipped, by the scan at mount as well. */
    for (i = 0u; i < SB_TRIES && a->sb_next_write + a->sb_entry_size <= a->geom.sector_size; i++) {
        uint32_t off = a->sb_next_write;
        a->sb_next_write += a->sb_entry_size;
        if (sb_write_entry(a, a->sb_active, off, a->sb_gen, a->next_recording_id,
                           a->next_order) == 0) {
            return 0;
        }
    }
    if (ohacp_arch_erase(a, (uint16_t)sb_addr(other)) != 0 ||
        sb_write_entry(a, other, 0u, gen, a->next_recording_id, a->next_order) != 0) {
        return OHACP_ARCHIVE_IOERR;
    }
    a->sb_active = other;
    a->sb_gen = gen;
    a->sb_next_write = a->sb_entry_size;
    return 0;
}

int ohacp_arch_read_record(ohacp_archive_t *a, uint32_t addr, ohacp_arec_t *rec,
                           uint8_t *payload_buf, uint32_t payload_cap, uint32_t *size)
{
    uint8_t h[OHACP_ARCH_REC_HDR];
    uint16_t crc;
    uint32_t len, total;
    *size = 0u;
    if (ohacp_arch_read(a, addr, h, OHACP_ARCH_REC_HDR) != 0) {
        return OHACP_ARCHIVE_IOERR;
    }
    if (ohacp_arch_is_erased(h, OHACP_ARCH_REC_HDR)) {
        return 0;
    }
    if (h[0] != REC_MAGIC) {
        return OHACP_ARCHIVE_IOERR; /* garbled, power cut mid header write */
    }
    len = ohacp_arch_le32(h + 4);
    crc = ohacp_arch_crc16(OHACP_ARCH_CRC_INIT, h, 12u);
    {
        /* A header that (by magic coincidence, or a power cut leaving the length field
         * still erased/garbled) claims a record extending past this sector is corrupt: never
         * read past the sector. Check len itself first (not len+HDR, which
         * could overflow back into range for a huge garbage len) against the sector space
         * left after this header, then it is safe to add OHACP_ARCH_REC_HDR. */
        uint32_t sector_off = addr % a->geom.sector_size;
        uint32_t space_left = a->geom.sector_size - sector_off;
        if (space_left < OHACP_ARCH_REC_HDR || len > space_left - OHACP_ARCH_REC_HDR) {
            return OHACP_ARCHIVE_IOERR;
        }
    }
    total = ohacp_arch_round_up(OHACP_ARCH_REC_HDR + len, a->geom.prog_unit);
    *size = total;
    if (len > 0u) {
        uint8_t buf[OHACP_CFG_ARCHIVE_PROG_MAX];
        uint32_t off = 0u;
        while (off < len) {
            uint32_t chunk = len - off;
            if (chunk > sizeof buf) {
                chunk = sizeof buf;
            }
            if (ohacp_arch_read(a, addr + OHACP_ARCH_REC_HDR + off, buf, (uint16_t)chunk) != 0) {
                return OHACP_ARCHIVE_IOERR;
            }
            crc = ohacp_arch_crc16(crc, buf, chunk);
            if (payload_buf != NULL && off + chunk <= payload_cap) {
                memcpy(payload_buf + off, buf, chunk);
            }
            off += chunk;
        }
    }
    if (crc != (uint16_t)(h[12] | (h[13] << 8))) {
        return OHACP_ARCHIVE_IOERR; /* power cut mid payload write, or corruption */
    }
    rec->type = h[1];
    rec->track = h[2];
    rec->aux = h[3];
    rec->len = len;
    rec->seq = ohacp_arch_le32(h + 8);
    return (int)total;
}

int ohacp_arch_write_record(uint32_t addr, ohacp_archive_t *a, const ohacp_arec_t *rec,
                            const uint8_t *payload)
{
    uint8_t h[OHACP_ARCH_REC_HDR];
    uint16_t crc;
    uint32_t total;
    h[0] = REC_MAGIC;
    h[1] = rec->type;
    h[2] = rec->track;
    h[3] = rec->aux;
    ohacp_arch_put_le32(h + 4, rec->len);
    ohacp_arch_put_le32(h + 8, rec->seq);
    crc = ohacp_arch_crc16(OHACP_ARCH_CRC_INIT, h, 12u);
    if (rec->len > 0u) {
        crc = ohacp_arch_crc16(crc, payload, rec->len);
    }
    h[12] = (uint8_t)crc;
    h[13] = (uint8_t)(crc >> 8);
    h[14] = 0xFFu;
    h[15] = 0xFFu;
    if (ohacp_arch_prog(a, addr, h, OHACP_ARCH_REC_HDR) != 0) {
        return -1;
    }
    total = ohacp_arch_round_up(OHACP_ARCH_REC_HDR + rec->len, a->geom.prog_unit);
    if (rec->len > 0u) {
        uint8_t buf[OHACP_CFG_ARCHIVE_PROG_MAX];
        uint32_t pad = total - OHACP_ARCH_REC_HDR; /* payload + trailing pad, prog_unit aligned */
        uint32_t off = 0u;
        while (off < pad) {
            uint32_t chunk = pad - off;
            if (chunk > sizeof buf) {
                chunk = sizeof buf;
            }
            memset(buf, 0xFFu, sizeof buf);
            if (off < rec->len) {
                uint32_t copy = rec->len - off < chunk ? rec->len - off : chunk;
                memcpy(buf, payload + off, copy);
            }
            if (ohacp_arch_prog(a, addr + OHACP_ARCH_REC_HDR + off, buf, chunk) != 0) {
                return -1;
            }
            off += chunk;
        }
    }
    return 0;
}
