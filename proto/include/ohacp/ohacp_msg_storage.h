/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Message bodies for stored recordings and catch-up (spec 5.6, 5.10, 6.9): LIST_RECORDINGS
 * records, GET_RECORDING_INFO segment records and RETAINED ranges, FETCH, FETCH_DONE,
 * STORAGE_STATE.
 */
#ifndef OHACP_MSG_STORAGE_H
#define OHACP_MSG_STORAGE_H

#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_msg_recording.h"
#include "ohacp/ohacp_msg_sync.h"
#include "ohacp/ohacp_wire.h"

#define OHACP_REC_ENTRY_LEN    22u
#define OHACP_LIST_HDR_LEN     3u          /* total u16, count u8 */
#define OHACP_INFO_HDR_LEN     6u          /* recording_id u32, more u8, count u8 */
#define OHACP_RETAINED_LEN     9u          /* track u8, from u32, to u32 */
#define OHACP_FETCH_REQ_LEN    13u
#define OHACP_SEQ_OPEN         0xFFFFFFFFu /* end_seq of a segment still open */
#define OHACP_FETCH_TO_END     0xFFFFFFFFu
#define OHACP_INFO_SEGS_MAX    16u         /* segment records kept by the reader */
#define OHACP_INFO_RANGES_MAX  16u         /* RETAINED ranges kept by the reader */

/* One LIST_RECORDINGS record. */
typedef struct {
    uint32_t recording_id;
    uint8_t state;
    uint8_t retention;
    uint8_t layout;
    uint8_t track_count;
    uint16_t segments;
    uint32_t start_utc_s;
    uint32_t duration_ms;
    uint32_t stored_bytes;
} ohacp_rec_entry_t;

void ohacp_rec_entry_write(ohacp_wr_t *w, const ohacp_rec_entry_t *in);
int ohacp_rec_entry_read(ohacp_rd_t *r, ohacp_rec_entry_t *out);

/* One GET_RECORDING_INFO segment record: SEGMENT_STARTED from offset 4, end_reason, end_seq
 * per track (OHACP_SEQ_OPEN while open). start.recording_id is not on the wire. */
typedef struct {
    ohacp_segment_started_t start;
    uint8_t end_reason;
    uint32_t end_seq[OHACP_TRACKS_MAX];
} ohacp_seg_record_t;

size_t ohacp_seg_record_len(uint8_t track_count);
void ohacp_seg_record_write(ohacp_wr_t *w, const ohacp_seg_record_t *in);
int ohacp_seg_record_read(ohacp_rd_t *r, uint32_t recording_id, ohacp_seg_record_t *out);

/* Number of the other party (spec 5.12): direction u8, then the encrypted number. TLV CALL_NUMBER of
 * GET_RECORDING_INFO, and after recording_id u32 the body of the CALL_NUMBER event. */
#define OHACP_CALL_NUMBER_MAX 24u

typedef struct {
    uint8_t direction;       /* OHACP_CALLDIR_* */
    uint8_t len;             /* 0: no number */
    uint8_t number[OHACP_CALL_NUMBER_MAX]; /* 0-9 + * #; encrypted on the wire (ohacp_number_crypt) */
} ohacp_call_number_t;

/* Returns OHACP_OK, or OHACP_E_MALFORMED for an empty or too long number. */
int ohacp_call_number_read(const uint8_t *body, size_t len, ohacp_call_number_t *out);
void ohacp_call_number_write(ohacp_wr_t *w, const ohacp_call_number_t *in);
/* Only the characters a number can have: 1, or 0 (a client drops the number then). */
int ohacp_call_number_valid(const uint8_t *number, size_t len);

/* GET_RECORDING_INFO response body, as read by a client. Records beyond OHACP_INFO_SEGS_MAX and
 * ranges beyond OHACP_INFO_RANGES_MAX are validated but not kept (truncated = 1). */
typedef struct {
    uint32_t recording_id;
    uint8_t more;
    uint8_t count;           /* segment records on the wire */
    uint8_t nsegs;           /* kept in segs */
    uint8_t truncated;
    ohacp_seg_record_t segs[OHACP_INFO_SEGS_MAX];
    uint8_t nretained;
    ohacp_seq_range_t retained[OHACP_INFO_RANGES_MAX];
    ohacp_call_number_t number; /* as on the wire: encrypted; len 0: none */
} ohacp_info_rsp_t;

int ohacp_info_rsp_read(const uint8_t *body, size_t len, ohacp_info_rsp_t *out);
/* RETAINED TLV (repeatable). */
void ohacp_retained_write(ohacp_wr_t *w, const ohacp_seq_range_t *g);
/* CALL_NUMBER TLV. */
void ohacp_call_number_tlv(ohacp_wr_t *w, const ohacp_call_number_t *in);

/* FETCH request body. */
typedef struct {
    uint32_t recording_id;
    uint8_t tracks;          /* bitmap */
    uint32_t from;
    uint32_t to;             /* exclusive; OHACP_FETCH_TO_END = to the end */
} ohacp_fetch_req_t;

int ohacp_fetch_req_read(const uint8_t *body, size_t len, ohacp_fetch_req_t *out);
void ohacp_fetch_req_write(ohacp_wr_t *w, const ohacp_fetch_req_t *in);

/* FETCH_DONE event body: handle u8, status u8. STORAGE_STATE: free_bytes u32, flags u8. */
typedef struct {
    uint32_t free_bytes;
    uint8_t flags;           /* bit 0: full */
} ohacp_storage_state_t;

void ohacp_storage_state_write(ohacp_wr_t *w, const ohacp_storage_state_t *in);
int ohacp_storage_state_read(const uint8_t *body, size_t len, ohacp_storage_state_t *out);

#endif /* OHACP_MSG_STORAGE_H */
