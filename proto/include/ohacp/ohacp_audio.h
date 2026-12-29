/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Audio messages (spec 4.6, 5.6): hdr [kind(2) track(2) n(4)], then seq16 (live, channel 1) or
 * handle u8 + seq u32 (catch-up, channel 2), then the body. Also frame iteration and
 * forward-only sequence restoration (spec 4.5).
 */
#ifndef OHACP_AUDIO_H
#define OHACP_AUDIO_H

#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_wire.h"

#define OHACP_LIVE_HDR_LEN      3u
#define OHACP_BULK_HDR_LEN      6u
#define OHACP_FRAMES_MAX        16u
#define OHACP_META_POSITION_LEN 10u
#define OHACP_META_ANCHOR_LEN   8u

typedef struct {
    uint8_t kind;          /* OHACP_KIND_* */
    uint8_t track;         /* 0..3 */
    uint8_t n;             /* frames - 1, gap reason, silence reason or meta subtype */
    uint8_t handle;        /* catch-up only */
    uint32_t seq;          /* seq16 for live messages, full sequence number for catch-up */
    const uint8_t *body;
    size_t body_len;
} ohacp_audio_msg_t;

uint8_t ohacp_audio_hdr_byte(uint8_t kind, uint8_t track, uint8_t n);

/* Parsers return OHACP_OK or OHACP_E_MALFORMED (catch-up rejects META). */
int ohacp_audio_parse_live(const uint8_t *msg, size_t len, ohacp_audio_msg_t *out);
int ohacp_audio_parse_bulk(const uint8_t *msg, size_t len, ohacp_audio_msg_t *out);

void ohacp_audio_write_live_hdr(ohacp_wr_t *w, uint8_t kind, uint8_t track, uint8_t n,
                                uint16_t seq16);
void ohacp_audio_write_bulk_hdr(ohacp_wr_t *w, uint8_t kind, uint8_t track, uint8_t n,
                                uint8_t handle, uint32_t seq);

/* GAP / SILENCE body: count u16. Returns OHACP_OK or OHACP_E_MALFORMED. */
int ohacp_audio_count(const ohacp_audio_msg_t *m, uint16_t *count);

/* META POSITION body: recording_id u32, segment u16, seq u32 (low 16 bits must equal seq16). */
typedef struct {
    uint32_t recording_id;
    uint16_t segment;
    uint32_t seq;
} ohacp_position_t;

int ohacp_audio_position(const ohacp_audio_msg_t *m, ohacp_position_t *out);
void ohacp_audio_write_position(ohacp_wr_t *w, uint8_t track, const ohacp_position_t *pos);
/* META TIME_ANCHOR body: anchor_us u64. */
int ohacp_audio_anchor(const ohacp_audio_msg_t *m, uint64_t *anchor_us);

/* Iterates the frames of a FRAMES body. frame_bytes == 0 means length-prefixed frames. */
typedef struct {
    const uint8_t *p;
    size_t len;
    size_t pos;
    uint16_t frame_bytes;
    uint8_t left;
} ohacp_frame_iter_t;

void ohacp_frame_iter_init(ohacp_frame_iter_t *it, const ohacp_audio_msg_t *m, uint16_t frame_bytes);
/* Returns 1 with the next frame, 0 when all frames were read, OHACP_E_MALFORMED on bad sizes. */
int ohacp_frame_next(ohacp_frame_iter_t *it, const uint8_t **frame, size_t *frame_len);

/* Forward-only restoration of a full sequence number from its low 16 bits (spec 4.5). */
uint32_t ohacp_seq_extend(uint32_t next, uint16_t seq16);

#endif /* OHACP_AUDIO_H */
