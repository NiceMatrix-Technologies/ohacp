/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Mount: rebuilds the in-RAM superblock and sector table from flash (ADR-0010 §4). */
#include "ohacp/ohacp_archive.h"

#include <string.h>

#include "ohacp_archive_io.h"

#define SB_MAGIC   0xB5u
#define SECT_MAGIC 0xA5u
#define SECT_VER   1u

static uint32_t sb_addr(uint8_t which)
{
    return which == 0u ? 0u : 1u;
}

typedef struct {
    uint16_t gen;
    uint32_t next_id, next_order, lost;
} sb_val_t;

/* Scans one superblock sector; returns the number of valid entries, the last one in *v, and the
 * offset of the first erased entry (past the last one if there is none) in *end. An entry cut by
 * a power loss is skipped: later ones count, and it is never programmed again. */
static uint32_t sb_scan(ohacp_archive_t *a, uint8_t which, sb_val_t *v, uint32_t *end)
{
    uint8_t e[OHACP_ARCH_SB_ENT];
    uint32_t off, found = 0;
    for (off = 0; off + a->sb_entry_size <= a->geom.sector_size; off += a->sb_entry_size) {
        if (ohacp_arch_read(a, sb_addr(which) * a->geom.sector_size + off, e,
                            OHACP_ARCH_SB_ENT) != 0) {
            continue;
        }
        if (ohacp_arch_is_erased(e, OHACP_ARCH_SB_ENT)) {
            break;
        }
        if (e[0] != SB_MAGIC ||
            ohacp_arch_crc16(OHACP_ARCH_CRC_INIT, e, 15u) != (uint16_t)(e[15] | (e[16] << 8))) {
            continue;
        }
        v->gen = (uint16_t)(e[1] | (e[2] << 8));
        v->next_id = ohacp_arch_le32(e + 3);
        v->next_order = ohacp_arch_le32(e + 7);
        v->lost = ohacp_arch_le32(e + 11);
        found++;
    }
    *end = off;
    return found;
}

static void mount_superblock(ohacp_archive_t *a)
{
    sb_val_t v0 = {0, 1, 1, 0}, v1 = {0, 1, 1, 0};
    const sb_val_t *v;
    uint32_t n0, n1, end0, end1;
    a->sb_entry_size = ohacp_arch_round_up(OHACP_ARCH_SB_ENT, a->geom.prog_unit);
    n0 = sb_scan(a, 0u, &v0, &end0);
    n1 = sb_scan(a, 1u, &v1, &end1);
    a->sb_active = (uint8_t)(n0 == 0u && n1 != 0u ? 1u : n1 != 0u && v1.gen > v0.gen ? 1u : 0u);
    v = a->sb_active ? &v1 : &v0;
    a->sb_gen = v->gen;
    a->sb_next_write = a->sb_active ? end1 : end0;
    a->next_recording_id = v->next_id;
    a->next_order = v->next_order;
    a->lost = v->lost;
}

/* Reads the first record of a data sector; 1 if it is a valid META, 0 otherwise. */
static int sector_has_valid_meta(ohacp_archive_t *a, uint16_t sector)
{
    ohacp_arec_t rec;
    uint32_t addr = (uint32_t)sector * a->geom.sector_size + OHACP_ARCH_SECTOR_HDR, size;
    return ohacp_arch_read_record(a, addr, &rec, NULL, 0u, &size) > 0 &&
           rec.type == OHACP_AREC_META;
}

static void mount_data_sectors(ohacp_archive_t *a)
{
    uint16_t i;
    uint32_t maxid = 0u, maxorder = 0u;
    for (i = 2u; i < a->geom.sector_count; i++) {
        uint8_t h[OHACP_ARCH_SECTOR_HDR];
        if (ohacp_arch_read(a, (uint32_t)i * a->geom.sector_size, h, OHACP_ARCH_SECTOR_HDR) !=
            0) {
            a->sector_state[i] = OHACP_ARCH_BAD; /* never erase what could not be read */
            continue;
        }
        if (ohacp_arch_is_erased(h, OHACP_ARCH_SECTOR_HDR)) {
            a->sector_state[i] = OHACP_ARCH_BLANK;
            continue;
        }
        if (h[0] != SECT_MAGIC || h[1] != SECT_VER ||
            ohacp_arch_crc16(OHACP_ARCH_CRC_INIT, h, 11u) != (uint16_t)(h[11] | (h[12] << 8))) {
            a->sector_state[i] = OHACP_ARCH_ORPHAN; /* garbled header: unreadable, needs erase */
            continue;
        }
        a->sector_id[i] = ohacp_arch_le32(h + 3);
        a->sector_order[i] = ohacp_arch_le32(h + 7);
        a->sector_state[i] = OHACP_ARCH_USED;
        if (a->sector_id[i] >= maxid) {
            maxid = a->sector_id[i] + 1u;
        }
        if (a->sector_order[i] >= maxorder) {
            maxorder = a->sector_order[i] + 1u;
        }
    }
    if (maxid > a->next_recording_id) {
        a->next_recording_id = maxid;
    }
    if (maxorder > a->next_order) {
        a->next_order = maxorder;
    }
    /* A recording is valid only if its lowest-order sector starts with a complete META. Any
     * other sector sharing its id, and every sector of an id that fails this test, is orphaned.
     */
    for (i = 2u; i < a->geom.sector_count; i++) {
        uint16_t head;
        if (a->sector_state[i] != OHACP_ARCH_USED) {
            continue;
        }
        head = ohacp_arch_head_sector(a, a->sector_id[i]);
        if (head == 0xFFFFu || !sector_has_valid_meta(a, head)) {
            a->sector_state[i] = OHACP_ARCH_ORPHAN;
        }
    }
}

int ohacp_archive_mount(ohacp_archive_t *a, const ohacp_archive_port_t *port,
                        const ohacp_archive_geom_t *geom)
{
    memset(a, 0, sizeof *a);
    if (port == NULL || port->read == NULL || port->prog == NULL || port->erase == NULL) {
        return -1;
    }
    if (geom->sector_count < 3u || geom->sector_count > OHACP_CFG_ARCHIVE_MAX_SECTORS ||
        geom->prog_unit == 0u || geom->prog_unit > 16u ||
        geom->sector_size < 4u * OHACP_ARCH_SECTOR_HDR ||
        geom->sector_size % geom->prog_unit != 0u) {
        return -1;
    }
    a->port = *port;
    a->geom = *geom;
    mount_superblock(a);
    mount_data_sectors(a);
    /* Continue the rotation over the sectors where it was (the order grows by one per
     * allocation): starting at the first sector after every boot would wear it out first. */
    a->alloc_from = (uint16_t)(2u + (a->next_order - 1u) % (a->geom.sector_count - 2u));
    return 0;
}

uint32_t ohacp_archive_capacity(const ohacp_archive_t *a)
{
    return (uint32_t)(a->geom.sector_count - 2u) * a->geom.sector_size;
}

int ohacp_arch_is_free(const ohacp_archive_t *a, uint16_t sector)
{
    return a->sector_state[sector] == OHACP_ARCH_FREE || a->sector_state[sector] == OHACP_ARCH_BLANK;
}

uint32_t ohacp_archive_free_bytes(const ohacp_archive_t *a)
{
    uint16_t i;
    uint32_t free_bytes = 0u;
    for (i = 2u; i < a->geom.sector_count; i++) {
        if (ohacp_arch_is_free(a, i)) {
            free_bytes += a->geom.sector_size;
        }
    }
    return free_bytes;
}

int ohacp_archive_has_free(const ohacp_archive_t *a)
{
    return ohacp_archive_free_bytes(a) > 0u;
}

uint32_t ohacp_archive_bytes_of(const ohacp_archive_t *a, uint32_t recording_id)
{
    uint16_t i;
    uint32_t n = 0u;
    for (i = 2u; i < a->geom.sector_count; i++) {
        if (a->sector_state[i] == OHACP_ARCH_USED && a->sector_id[i] == recording_id) {
            n += a->geom.sector_size;
        }
    }
    return n;
}

void ohacp_archive_note_lost(ohacp_archive_t *a)
{
    a->lost++;
    a->sb_dirty = 1u;
}

int ohacp_archive_has_orphans(const ohacp_archive_t *a)
{
    uint16_t i;
    for (i = 2u; i < a->geom.sector_count; i++) {
        if (a->sector_state[i] == OHACP_ARCH_ORPHAN) {
            return 1;
        }
    }
    return 0;
}
