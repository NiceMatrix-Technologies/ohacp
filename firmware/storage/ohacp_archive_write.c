/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Writer side: starting/continuing/deleting recordings (ADR-0010 §2-4). */
#include "ohacp/ohacp_archive.h"

#include <string.h>

#include "ohacp_archive_io.h"

#define SECT_MAGIC 0xA5u
#define SECT_VER   1u
#define WRITE_TRIES 3u /* sectors tried for one write before it counts as a flash error */

/* Finds and claims the next free sector (round-robin). Returns its index, or 0xFFFF if none.
 * One that was not checked since mount is checked now: an erase cut by a power loss can leave a
 * blank header in front of old data. */
static uint16_t claim_sector(ohacp_archive_t *a)
{
    uint16_t i, n = a->geom.sector_count;
    for (i = 0u; i < n - 2u; i++) {
        uint16_t idx = (uint16_t)(2u + (a->alloc_from - 2u + i) % (n - 2u));
        if (a->sector_state[idx] == OHACP_ARCH_BLANK && !ohacp_arch_sector_blank(a, idx)) {
            a->sector_state[idx] = OHACP_ARCH_ORPHAN; /* erased again when idle */
        }
        if (ohacp_arch_is_free(a, idx)) {
            a->alloc_from = (uint16_t)(idx + 1u);
            return idx;
        }
    }
    return 0xFFFFu;
}

/* Writes the header of an erased sector for recording_id with the next order. */
static int sector_header(ohacp_archive_t *a, uint16_t idx, uint32_t recording_id)
{
    uint32_t order = a->next_order;
    uint8_t h[OHACP_ARCH_SECTOR_HDR];
    uint16_t crc;
    a->next_order = order + 1u;
    a->sb_dirty = 1u; /* persisted later by ohacp_archive_sb_sync(); mount also rebuilds it */
    memset(h, 0, sizeof h);
    h[0] = SECT_MAGIC;
    h[1] = SECT_VER;
    h[2] = 0u;
    ohacp_arch_put_le32(h + 3, recording_id);
    ohacp_arch_put_le32(h + 7, order);
    crc = ohacp_arch_crc16(OHACP_ARCH_CRC_INIT, h, 11u);
    h[11] = (uint8_t)crc;
    h[12] = (uint8_t)(crc >> 8);
    if (ohacp_arch_prog(a, (uint32_t)idx * a->geom.sector_size, h, OHACP_ARCH_SECTOR_HDR) != 0) {
        a->sector_state[idx] = OHACP_ARCH_BAD;
        return OHACP_ARCHIVE_IOERR;
    }
    a->sector_id[idx] = recording_id;
    a->sector_order[idx] = order;
    a->sector_state[idx] = OHACP_ARCH_USED;
    return 0;
}

/* Allocates a sector for recording_id and makes it the write position. */
static int alloc_sector_for(ohacp_archive_t *a, uint32_t recording_id)
{
    uint8_t i;
    for (i = 0u; i < WRITE_TRIES; i++) {
        uint16_t idx = claim_sector(a);
        if (idx == 0xFFFFu) {
            return OHACP_ARCHIVE_FULL;
        }
        if (sector_header(a, idx, recording_id) == 0) {
            a->open_recording_id = recording_id;
            a->open_sector = idx;
            a->open_off = OHACP_ARCH_SECTOR_HDR;
            return 0;
        }
    }
    return OHACP_ARCHIVE_IOERR;
}

/* Writes one record of total encoded bytes at the write position. */
static int write_here(ohacp_archive_t *a, const ohacp_arec_t *rec, const uint8_t *payload,
                      uint32_t total)
{
    if (ohacp_arch_write_record((uint32_t)a->open_sector * a->geom.sector_size + a->open_off, a,
                                rec, payload) != 0) {
        a->open_off = a->geom.sector_size; /* partly programmed: nothing more in this sector */
        return OHACP_ARCHIVE_IOERR;
    }
    a->open_off += total;
    return 0;
}

uint32_t ohacp_archive_begin(ohacp_archive_t *a, const uint8_t *meta_payload, uint16_t meta_len)
{
    uint32_t total = ohacp_arch_round_up(OHACP_ARCH_REC_HDR + (uint32_t)meta_len, a->geom.prog_unit);
    ohacp_arec_t rec;
    uint8_t i;
    if (OHACP_ARCH_SECTOR_HDR + total > a->geom.sector_size) {
        return 0u;
    }
    rec.type = OHACP_AREC_META;
    rec.track = 0u;
    rec.aux = 0u;
    rec.len = meta_len;
    rec.seq = 0u;
    for (i = 0u; i < WRITE_TRIES; i++) {
        /* A new id each time: the first sector of a recording must hold its META, so one that
         * did not take it cannot belong to the recording. */
        uint32_t id = a->next_recording_id++;
        a->sb_dirty = 1u;
        if (alloc_sector_for(a, id) != 0) {
            break;
        }
        if (write_here(a, &rec, meta_payload, total) == 0) {
            return id;
        }
        a->sector_state[a->open_sector] = OHACP_ARCH_BAD;
    }
    a->open_recording_id = 0u;
    return 0u;
}

int ohacp_archive_resume(ohacp_archive_t *a, uint32_t recording_id)
{
    uint16_t best, i, cur = 0xFFFFu;
    uint32_t best_order = 0u;
    if (a->open_recording_id == recording_id) {
        return 0;
    }
    for (i = 2u; i < a->geom.sector_count; i++) {
        if (a->sector_state[i] == OHACP_ARCH_USED && a->sector_id[i] == recording_id &&
            (cur == 0xFFFFu || a->sector_order[i] > best_order)) {
            cur = i;
            best_order = a->sector_order[i];
        }
    }
    best = cur;
    if (best == 0xFFFFu) {
        return -1;
    }
    a->open_recording_id = recording_id;
    a->open_sector = best;
    a->open_off = OHACP_ARCH_SECTOR_HDR;
    while (a->open_off + OHACP_ARCH_REC_HDR <= a->geom.sector_size) {
        ohacp_arec_t rec;
        uint32_t addr = (uint32_t)best * a->geom.sector_size + a->open_off, size;
        int n = ohacp_arch_read_record(a, addr, &rec, NULL, 0u, &size);
        if (n < 0) {
            a->open_off = a->geom.sector_size; /* cut by a power loss: continue in a new sector */
            break;
        }
        if (n == 0) {
            break;
        }
        a->open_off += (uint32_t)n;
    }
    return 0;
}

int ohacp_archive_append(ohacp_archive_t *a, uint32_t recording_id, const ohacp_arec_t *rec,
                         const uint8_t *payload)
{
    uint32_t total;
    int rc = OHACP_ARCHIVE_IOERR;
    uint8_t i;
    if (a->open_recording_id != recording_id) {
        if (ohacp_archive_resume(a, recording_id) != 0) {
            return OHACP_ARCHIVE_IOERR;
        }
    }
    total = ohacp_arch_round_up(OHACP_ARCH_REC_HDR + rec->len, a->geom.prog_unit);
    if (OHACP_ARCH_SECTOR_HDR + total > a->geom.sector_size) {
        return OHACP_ARCHIVE_IOERR; /* payload too big for a sector; caller must split */
    }
    for (i = 0u; i < WRITE_TRIES && rc != 0; i++) { /* a write that fails moves to a new sector */
        if (a->open_off + total > a->geom.sector_size &&
            (rc = alloc_sector_for(a, recording_id)) != 0) {
            return rc;
        }
        rc = write_here(a, rec, payload, total);
    }
    return rc;
}

int ohacp_archive_delete(ohacp_archive_t *a, uint32_t recording_id)
{
    uint16_t i, head = ohacp_arch_head_sector(a, recording_id);
    int rc = 0;
    if (head == 0xFFFFu) {
        return 0; /* already gone */
    }
    if (ohacp_arch_erase(a, head) == 0) {
        a->sector_state[head] = OHACP_ARCH_FREE;
    } else { /* worn out: a cleared header keeps the recording from coming back after a reboot */
        static const uint8_t gone[OHACP_ARCH_SECTOR_HDR] = {0};
        rc = ohacp_arch_prog(a, (uint32_t)head * a->geom.sector_size, gone, sizeof gone) == 0
                 ? 0
                 : OHACP_ARCHIVE_IOERR;
        a->sector_state[head] = OHACP_ARCH_BAD;
    }
    for (i = 2u; i < a->geom.sector_count; i++) {
        if (a->sector_state[i] == OHACP_ARCH_USED && a->sector_id[i] == recording_id) {
            a->sector_state[i] = OHACP_ARCH_ORPHAN;
        }
    }
    if (a->open_recording_id == recording_id) {
        a->open_recording_id = 0u;
    }
    return rc;
}

int ohacp_archive_sweep_orphans(ohacp_archive_t *a)
{
    uint16_t i;
    for (i = 2u; i < a->geom.sector_count; i++) {
        if (a->sector_state[i] == OHACP_ARCH_ORPHAN) {
            a->sector_state[i] = ohacp_arch_erase(a, i) == 0 ? OHACP_ARCH_FREE : OHACP_ARCH_BAD;
            return 1;
        }
    }
    for (i = 2u; i < a->geom.sector_count; i++) {
        if (a->sector_state[i] == OHACP_ARCH_BLANK) {
            a->sector_state[i] = ohacp_arch_sector_blank(a, i) ? OHACP_ARCH_FREE : OHACP_ARCH_ORPHAN;
            return 1;
        }
    }
    return 0;
}

int ohacp_archive_sb_sync(ohacp_archive_t *a)
{
    if (!a->sb_dirty) {
        return 0;
    }
    a->sb_dirty = 0u; /* one attempt per change: a worn superblock must not be erased forever */
    return ohacp_arch_sb_persist(a);
}
