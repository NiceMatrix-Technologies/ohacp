/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Flash log for ARCHIVE recordings (ADR-0010, spec 5.4-5.8). Pure module over three platform
 * callbacks (read/prog/erase); no RAM ring is kept here, everything that matters is on flash so
 * a reboot (or a power cut mid-write) loses at most the record being written.
 *
 * Layout (format version 1), all addresses relative to the area the platform dedicates to
 * ARCHIVE:
 *   - sector 0 and 1: superblock, written as an appending log of fixed-size entries; one
 *     holds the current value while the other is erased and refilled when the first is full.
 *   - sector 2..N-1: data sectors, each belonging to exactly one recording. The sector header
 *     (16 bytes, OHACP_ARCH_SECTOR_HDR) carries the owning recording_id and a global monotonic
 *     allocation order; sectors of one recording are read in order of this field.
 *   - inside a data sector, records (OHACP_ARCH_REC_HDR-byte header + payload, padded up to the
 *     next multiple of the programming unit) are appended until the sector is full or the
 *     recording moves on; the CRC-16 in the record header covers header and payload, so a
 *     damaged record (power cut, worn cells) is detected and skipped.
 *
 * Nothing here trusts a flash operation because it returned success: programmed bytes are read
 * back, erased sectors are checked to be blank (also at mount, where an erase may have been cut
 * by a power loss), and a write that does not read back is repeated in another sector.
 *
 * This module never allocates and keeps only a small per-call scratch buffer; the caller (core
 * integration, out of this module) is responsible for building the in-RAM recording table used
 * to answer LIST_RECORDINGS / GET_RECORDING_INFO.
 */
#ifndef OHACP_ARCHIVE_H
#define OHACP_ARCHIVE_H

#include <stdint.h>

#include "ohacp_config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Record types (one byte), spec 5.4/5.6/6.9. */
#define OHACP_AREC_META      0x01u /* first record of a recording */
#define OHACP_AREC_SEG_START 0x02u
#define OHACP_AREC_SEG_END   0x03u
#define OHACP_AREC_FRAME     0x04u
#define OHACP_AREC_GAP       0x05u
#define OHACP_AREC_ACCESS    0x06u
#define OHACP_AREC_START     0x09u /* start of the recording, UTC s (replaces META's) */
#define OHACP_AREC_NUMBER    0x08u /* number of the other party */
#define OHACP_AREC_STOP      0x07u

#define OHACP_ARCH_SECTOR_HDR 16u /* magic+ver+reserved+recording_id+order+crc16, padded */
#define OHACP_ARCH_REC_HDR    16u /* magic+type+track+aux+len(u32)+seq(u32)+crc16, padded */

/* Platform callbacks (ADR-0010 §1). All three NULL disables ARCHIVE entirely. */
typedef struct {
    /* Reads n bytes at addr into buf. Returns 0 on success. */
    int (*read)(void *user, uint32_t addr, uint8_t *buf, uint16_t n);
    /* Programs n bytes at addr (addr and n aligned to prog_unit, within one sector, n <=
     * OHACP_CFG_ARCHIVE_PROG_MAX): only clears bits (1 -> 0). Returns 0 on success. */
    int (*prog)(void *user, uint32_t addr, const uint8_t *data, uint16_t n);
    /* Erases one sector to all-0xFF. Returns 0 on success. */
    int (*erase)(void *user, uint16_t sector);
    void *user;
} ohacp_archive_port_t;

typedef struct {
    uint16_t sector_count;   /* total sectors including the 2 superblock sectors, <= 250 */
    uint32_t sector_size;    /* bytes, multiple of prog_unit */
    uint8_t prog_unit;       /* 1-16 */
} ohacp_archive_geom_t;

/* One appended record, as handed to/from the module. Payload lives in a caller buffer. */
typedef struct {
    uint8_t type;
    uint8_t track;   /* 0-3, meaning depends on type */
    uint8_t aux;      /* gap reason / seg-end reason / flags, by type */
    uint32_t len;     /* payload bytes */
    uint32_t seq;     /* first frame seq (FRAME/GAP) or spec-defined meaning by type */
} ohacp_arec_t;

/* A read cursor over one recording's records, in sector-order / append-order. */
typedef struct {
    uint16_t sector;   /* current data sector */
    uint32_t off;      /* byte offset of the next record header within the sector */
    uint32_t recording_id;
    uint8_t valid;
} ohacp_archive_cursor_t;

/* Per-sector bookkeeping, rebuilt at mount; sized at compile time (OHACP_CFG_ARCHIVE_MAX_SECTORS,
 * geom.sector_count must not exceed it). */
#define OHACP_ARCH_TABLE_N (OHACP_CFG_ARCHIVE_MAX_SECTORS > 0 ? OHACP_CFG_ARCHIVE_MAX_SECTORS : 1)
#define OHACP_ARCH_FREE   0u /* erased and checked */
#define OHACP_ARCH_USED   1u
#define OHACP_ARCH_ORPHAN 2u /* needs an erase: no recording with a valid META owns it */
#define OHACP_ARCH_BLANK  3u /* erased header at mount, the rest is checked when idle or used */
#define OHACP_ARCH_BAD    4u /* does not erase, program or read: not used until the next mount */

typedef struct {
    ohacp_archive_port_t port;
    ohacp_archive_geom_t geom;
    /* Superblock state, rebuilt at mount and kept current. */
    uint8_t sb_active;        /* 0 or 1: which of sectors {0,1} is the live superblock */
    uint16_t sb_gen;          /* generation stamped in the active superblock's entries */
    uint32_t sb_entry_size;   /* superblock entry size, rounded up to prog_unit */
    uint32_t sb_next_write;   /* next free offset inside the active superblock sector */
    uint32_t next_recording_id;
    uint32_t next_order;
    uint8_t sb_dirty;         /* counters changed since the superblock was last written */
    uint32_t lost;            /* recordings deleted by the device to make room (never synced) */
    /* Allocation cursor: next sector to probe for a free one (round-robin, spec 5.8.4). */
    uint16_t alloc_from;
    /* Write cursor of the recording currently being appended to (0 = none open). */
    uint32_t open_recording_id;
    uint16_t open_sector;
    uint32_t open_off;
    /* Sector table, index 2..sector_count-1 used (0,1 are the superblock). */
    uint32_t sector_id[OHACP_ARCH_TABLE_N];
    uint32_t sector_order[OHACP_ARCH_TABLE_N];
    uint8_t sector_state[OHACP_ARCH_TABLE_N];
} ohacp_archive_t;

/* Mounts (scans) the whole area and rebuilds the superblock/allocation state. Orphan sectors
 * (data sectors whose recording has no valid META, e.g. a recording cut by DELETE mid-erase, or
 * by a power cut before META finished) and sectors not yet checked to be blank are left as-is:
 * the caller should call ohacp_archive_sweep_orphans() when idle (no call audio, per
 * OHACP_CFG_ARCHIVE_ERASE_IN_CALL). Returns 0 on success, <0 on an unusable area (bad geometry or I/O error). */
int ohacp_archive_mount(ohacp_archive_t *a, const ohacp_archive_port_t *port,
                        const ohacp_archive_geom_t *geom);

/* Counts one recording deleted to make room before a client deleted it (persisted with the
 * superblock, see ohacp_archive_sb_sync). */
void ohacp_archive_note_lost(ohacp_archive_t *a);

/* 1 if sectors of deleted recordings are still waiting for ohacp_archive_sweep_orphans(). */
int ohacp_archive_has_orphans(const ohacp_archive_t *a);
/* 1 if at least one erased data sector is available (one not checked yet counts). */
int ohacp_archive_has_free(const ohacp_archive_t *a);
/* Flash bytes (whole sectors) held by one recording. */
uint32_t ohacp_archive_bytes_of(const ohacp_archive_t *a, uint32_t recording_id);
/* Writes the counters to the superblock if they changed, once per change. Allocation never
 * writes it (mount rebuilds the counters from the sector headers); call this only when an erase
 * is allowed, since switching superblock sectors erases one (ADR-0010 §2). Returns 0 or <0 on
 * I/O error. */
int ohacp_archive_sb_sync(ohacp_archive_t *a);

/* Bytes held by erased (free) data sectors right now. */
uint32_t ohacp_archive_free_bytes(const ohacp_archive_t *a);
/* Total data-sector capacity (BUFFER_CAP.archive_bytes). */
uint32_t ohacp_archive_capacity(const ohacp_archive_t *a);

/* Starts a new recording: writes its META record to a freshly allocated sector. meta_payload is
 * the spec 5.4/6.9 META body (retention, layout, start UTC, access set + binding ids), opaque to
 * this module. Returns the new recording_id (> 0), or 0 if there is no free sector. */
uint32_t ohacp_archive_begin(ohacp_archive_t *a, const uint8_t *meta_payload, uint16_t meta_len);

/* Appends one record to the currently open recording (the one from ohacp_archive_begin, or the
 * last one reopened by ohacp_archive_resume). Allocates a new sector automatically when the
 * current one is full, or did not take the record. Returns 0 once the record is readable on
 * flash, OHACP_ARCHIVE_FULL if no free sector is left (the caller records a GAP instead and must
 * not retry the same bytes), OHACP_ARCHIVE_IOERR if several sectors in a row do not take it. */
#define OHACP_ARCHIVE_FULL (-1)
#define OHACP_ARCHIVE_IOERR (-2)
int ohacp_archive_append(ohacp_archive_t *a, uint32_t recording_id, const ohacp_arec_t *rec,
                         const uint8_t *payload);

/* Re-opens a recording for further appends (e.g. after a reboot without STOP, spec 5.4). No-op
 * if it is already the open recording. Returns 0 on success, <0 if recording_id is unknown. */
int ohacp_archive_resume(ohacp_archive_t *a, uint32_t recording_id);

/* Deletes a recording: erases the sector holding its META first (so a power cut after this call
 * never leaves a visible, readable recording), then marks its other sectors orphaned for
 * ohacp_archive_sweep_orphans(). Returns 0 on success (including "already gone"); <0 if the
 * sector can neither be erased nor overwritten: gone now, but it comes back at the next mount. */
int ohacp_archive_delete(ohacp_archive_t *a, uint32_t recording_id);

/* Idle work on at most one sector: erases an orphaned one (never the sector holding a live
 * META), or else checks one that looked erased at mount. Returns 1 if there was one, 0 if nothing
 * is left to do. Call repeatedly while idle. A sector that cannot be erased is set aside. */
int ohacp_archive_sweep_orphans(ohacp_archive_t *a);

/* Opens a read cursor positioned at the first record of recording_id (its META). Returns 0 on
 * success, <0 if recording_id is not mounted. */
int ohacp_archive_seek(ohacp_archive_t *a, uint32_t recording_id, ohacp_archive_cursor_t *cur);
/* Reads the next record and advances the cursor. Payload (rec->len bytes) is copied into
 * payload_buf if non-NULL and payload_cap >= rec->len. Returns 1 if a record was read, 0 at
 * end-of-recording. Damaged or unreadable records are skipped: the caller sees the missing
 * sequence numbers and reports them as a gap. */
int ohacp_archive_next(ohacp_archive_t *a, ohacp_archive_cursor_t *cur, ohacp_arec_t *rec,
                       uint8_t *payload_buf, uint32_t payload_cap);

/* Lists recording ids currently mounted (valid META, not deleted), newest first is not
 * guaranteed; order is by lowest sector `order` i.e. creation order. Returns the count written
 * into out (<= cap). */
uint16_t ohacp_archive_list(const ohacp_archive_t *a, uint32_t *out, uint16_t cap);

#ifdef __cplusplus
}
#endif

#endif /* OHACP_ARCHIVE_H */
