/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * RAM retention store for SPOOL recordings (spec 5.4, 5.5, SPOOL_VOLATILE): a byte ring of
 * records, each [type << 4 | slot << 2 | track][aux][len u16][seq u32] + payload.
 *   FRAME: one encoded frame (len = payload bytes), aux = OHACP_SREC_* flags.
 *   GAP:   len = count of missing frames from seq, aux = gap reason.
 *   TOMB:  released record (payload kept until it reaches the head).
 * slot is the recording slot (0-3). Records of one (slot, track) are in sequence order.
 * Bit 7 of the first header byte is HOLD: the record must reach flash first (ARCHIVE, ADR-0010).
 * Records appended for a slot in hold_mask get it; ohacp_spool_unhold() clears it.
 * Positions are absolute byte counters (wrapping u32): valid while pos - base < used.
 *
 * Space policy: records are only removed from the head. When a new record does not fit, head
 * records that are released (TOMB), already delivered (FRAME with SENT) or gap markers are
 * evicted; unacknowledged undelivered frames are never overwritten (spec 5.4). HOLD records
 * are never evicted nor released by ohacp_spool_release() (only by ohacp_spool_release_slot).
 * No locking here; the device core serialises access.
 */
#ifndef OHACP_SPOOL_H
#define OHACP_SPOOL_H

#include <stdint.h>

#include "ohacp/ohacp_ring.h"

#define OHACP_SPOOL_HDR    8u
#define OHACP_SPOOL_SLOTS  4u

#define OHACP_SREC_FRAME 0u
#define OHACP_SREC_GAP   1u
#define OHACP_SREC_TOMB  2u

/* FRAME aux flags */
#define OHACP_SREC_SENT 0x01u  /* delivered (live or catch-up): may be evicted for space */
#define OHACP_SREC_VAR  0x02u  /* variable-length codec (length-prefixed in messages) */

typedef struct {
    uint8_t type, slot, track, aux;
    uint8_t hold;     /* HOLD bit (ARCHIVE: not yet on flash) */
    uint16_t len;     /* payload bytes (FRAME, TOMB) or count (GAP) */
    uint32_t seq;
    uint32_t pos;     /* absolute position of the header */
} ohacp_srec_t;

typedef struct {
    ohacp_ring_t ring;
    uint32_t base;                     /* absolute position of the oldest byte */
    uint32_t bytes[OHACP_SPOOL_SLOTS];  /* bytes held per slot (headers included) */
    uint32_t last;                     /* position of the newest record (gap merging) */
    uint8_t has_last;
    uint32_t evicted;                  /* delivered frames released without acknowledgement */
    uint8_t hold_mask;                 /* slots whose new records get HOLD */
    uint32_t held[OHACP_SPOOL_SLOTS];  /* bytes of HOLD records per slot */
} ohacp_spool_t;

void ohacp_spool_init(ohacp_spool_t *s, uint8_t *buf, uint16_t cap);
void ohacp_spool_clear(ohacp_spool_t *s);
uint32_t ohacp_spool_end(const ohacp_spool_t *s);
/* Percentage of the store in use. */
uint8_t ohacp_spool_level(const ohacp_spool_t *s);

/* Appends a frame; returns 1 and its position in *pos (may be NULL), or 0 if it does not fit
 * even after evicting what may be evicted. */
int ohacp_spool_put_frame(ohacp_spool_t *s, uint8_t slot, uint8_t track, uint32_t seq,
                          uint8_t aux, const uint8_t *data, uint16_t len, uint32_t *pos);
/* Records count missing frames from seq (merged into the newest record when contiguous).
 * Returns the number recorded (count is capped at 65535 per record), 0 if no room. */
uint32_t ohacp_spool_put_gap(ohacp_spool_t *s, uint8_t slot, uint8_t track, uint32_t seq,
                             uint32_t count, uint8_t reason);

/* Reads the record at pos; returns its total size, or 0 if pos is not a stored record. */
uint16_t ohacp_spool_read(const ohacp_spool_t *s, uint32_t pos, ohacp_srec_t *out);
void ohacp_spool_payload(const ohacp_spool_t *s, const ohacp_srec_t *r, uint8_t *dst);
void ohacp_spool_set_aux(ohacp_spool_t *s, const ohacp_srec_t *r, uint8_t aux);
/* Clears HOLD. durable: the record reached flash, so a frame is also marked SENT (its bytes
 * may go); otherwise it stays retained like a SPOOL frame. */
void ohacp_spool_unhold(ohacp_spool_t *s, const ohacp_srec_t *r, int durable);
/* Sets or clears HOLD for every new record of a slot. */
void ohacp_spool_hold_slot(ohacp_spool_t *s, uint8_t slot, int on);

/* Releases records of (slot, track) covered by [from, to): frames and gaps fully inside are
 * released, gaps overlapping one end are shortened. Frees what reached the head. */
void ohacp_spool_release(ohacp_spool_t *s, uint8_t slot, uint8_t track, uint32_t from,
                         uint32_t to);
/* Releases every record of a slot. */
void ohacp_spool_release_slot(ohacp_spool_t *s, uint8_t slot);

#endif /* OHACP_SPOOL_H */
