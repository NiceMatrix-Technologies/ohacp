/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Reader side: cursor iteration over one recording's records, and listing recordings. */
#include "ohacp/ohacp_archive.h"

#include "ohacp_archive_io.h"

int ohacp_archive_seek(ohacp_archive_t *a, uint32_t recording_id, ohacp_archive_cursor_t *cur)
{
    uint16_t head = ohacp_arch_head_sector(a, recording_id);
    if (head == 0xFFFFu) {
        return -1;
    }
    cur->sector = head;
    cur->off = OHACP_ARCH_SECTOR_HDR;
    cur->recording_id = recording_id;
    cur->valid = 1u;
    return 0;
}

int ohacp_archive_next(ohacp_archive_t *a, ohacp_archive_cursor_t *cur, ohacp_arec_t *rec,
                       uint8_t *payload_buf, uint32_t payload_cap)
{
    while (cur->valid) {
        uint16_t nextsec;
        /* A sector may be filled to its last bytes: no room for another record header is the end
         * of the sector, not a record to read (the next bytes belong to another sector). */
        while (cur->off + OHACP_ARCH_REC_HDR <= a->geom.sector_size) {
            uint32_t addr = (uint32_t)cur->sector * a->geom.sector_size + cur->off, size = 0u;
            int n = ohacp_arch_read_record(a, addr, rec, payload_buf, payload_cap, &size);
            if (n == 0) {
                break; /* erased: end of this sector's records */
            }
            /* A damaged record only costs itself when its length is plausible (the next record is
             * checked by its own CRC); otherwise the rest of this sector. */
            cur->off += n > 0 ? (uint32_t)n : size != 0u ? size : a->geom.sector_size;
            if (n > 0) {
                return 1;
            }
        }
        nextsec = ohacp_arch_next_sector(a, cur->recording_id, a->sector_order[cur->sector]);
        if (nextsec == 0xFFFFu) {
            cur->valid = 0u;
            break;
        }
        cur->sector = nextsec;
        cur->off = OHACP_ARCH_SECTOR_HDR;
    }
    return 0;
}

uint16_t ohacp_archive_list(const ohacp_archive_t *a, uint32_t *out, uint16_t cap)
{
    uint16_t i, n = 0u;
    for (i = 2u; i < a->geom.sector_count; i++) {
        uint16_t j;
        int dup = 0;
        if (a->sector_state[i] != OHACP_ARCH_USED) {
            continue;
        }
        for (j = 0u; j < n; j++) {
            if (out[j] == a->sector_id[i]) {
                dup = 1;
                break;
            }
        }
        if (!dup && n < cap) {
            out[n++] = a->sector_id[i];
        }
    }
    return n;
}
