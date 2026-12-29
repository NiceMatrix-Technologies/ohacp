/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Message bodies for recording control and state (spec 4.4, 5.1-5.3, 5.10): STREAM_CONFIG,
 * START_RECORDING, SEGMENT_STARTED / SEGMENT_ENDED and the state events. Also the sample-rate and
 * frame-duration code tables.
 */
#ifndef OHACP_MSG_RECORDING_H
#define OHACP_MSG_RECORDING_H

#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_wire.h"

#define OHACP_PREFS_MAX          8u
#define OHACP_TRACKS_MAX         4u
#define OHACP_STREAM_CONFIG_LEN  6u
#define OHACP_TRACK_DESC_LEN     22u

/* Code tables (spec 7.10, 7.11). Return 0 for unknown codes. */
uint32_t ohacp_rate_hz(uint8_t rate_code);
uint32_t ohacp_duration_us(uint8_t duration_code);
/* Samples per frame for a rate and duration code; 0 if not an integer or unknown. */
uint16_t ohacp_samples_per_frame(uint8_t rate_code, uint8_t duration_code);

typedef struct {
    uint8_t layout;
    uint8_t codec;
    uint8_t rate;
    uint8_t duration;
    uint8_t kbps;
} ohacp_stream_config_t;

typedef struct {
    uint8_t retention;
    uint8_t flags;
    uint8_t count;
    ohacp_stream_config_t prefs[OHACP_PREFS_MAX];
} ohacp_start_req_t;

int ohacp_start_req_read(const uint8_t *body, size_t len, ohacp_start_req_t *out);
void ohacp_start_req_write(ohacp_wr_t *w, const ohacp_start_req_t *in);

/* SET_STREAM_CONFIG request body (spec 5.3). */
typedef struct {
    uint32_t recording_id;
    uint8_t count;
    ohacp_stream_config_t prefs[OHACP_PREFS_MAX];
} ohacp_set_config_req_t;

int ohacp_set_config_req_read(const uint8_t *body, size_t len, ohacp_set_config_req_t *out);
void ohacp_set_config_req_write(ohacp_wr_t *w, const ohacp_set_config_req_t *in);

typedef struct {
    uint8_t track;
    uint8_t source;
    uint8_t codec;
    uint8_t rate;
    uint16_t spf;
    uint8_t kbps;
    uint16_t frame_bytes;
    uint8_t flags;
    uint32_t first_seq;
    uint64_t anchor_us;
} ohacp_track_desc_t;

typedef struct {
    uint32_t recording_id;
    uint16_t segment;
    uint8_t reason;
    uint8_t layout;
    uint8_t track_count;
    ohacp_track_desc_t tracks[OHACP_TRACKS_MAX];
} ohacp_segment_started_t;

int ohacp_segment_started_read(const uint8_t *body, size_t len, ohacp_segment_started_t *out);
void ohacp_segment_started_write(ohacp_wr_t *w, const ohacp_segment_started_t *in);
/* The same body from offset 4 (segment .. track descriptors), as used in GET_RECORDING_INFO
 * segment records (spec 5.6). The reader leaves recording_id untouched. */
int ohacp_segment_body_read(ohacp_rd_t *r, ohacp_segment_started_t *out);
void ohacp_segment_body_write(ohacp_wr_t *w, const ohacp_segment_started_t *in);
/* Index of the descriptor for a track number, or -1. */
int ohacp_segment_track_index(const ohacp_segment_started_t *s, uint8_t track);

typedef struct {
    uint32_t recording_id;
    uint16_t segment;
    uint8_t reason;
    uint8_t track_count;
    uint8_t track[OHACP_TRACKS_MAX];
    uint32_t end_seq[OHACP_TRACKS_MAX];
} ohacp_segment_ended_t;

int ohacp_segment_ended_read(const uint8_t *body, size_t len, ohacp_segment_ended_t *out);
void ohacp_segment_ended_write(ohacp_wr_t *w, const ohacp_segment_ended_t *in);

typedef struct {
    uint8_t state;
    uint8_t route;
    uint8_t sco_codec;
} ohacp_call_state_t;

typedef struct {
    uint32_t recording_id;
    uint8_t state;
    uint8_t retention;
    uint8_t reason;
} ohacp_recording_state_t;

typedef struct {
    uint8_t level;
    uint32_t pending_bytes;
    uint8_t flags;
} ohacp_buffer_state_t;

int ohacp_call_state_read(const uint8_t *body, size_t len, ohacp_call_state_t *out);
int ohacp_recording_state_read(const uint8_t *body, size_t len, ohacp_recording_state_t *out);
int ohacp_buffer_state_read(const uint8_t *body, size_t len, ohacp_buffer_state_t *out);
void ohacp_call_state_write(ohacp_wr_t *w, const ohacp_call_state_t *in);
void ohacp_recording_state_write(ohacp_wr_t *w, const ohacp_recording_state_t *in);
void ohacp_buffer_state_write(ohacp_wr_t *w, const ohacp_buffer_state_t *in);

#endif /* OHACP_MSG_RECORDING_H */
