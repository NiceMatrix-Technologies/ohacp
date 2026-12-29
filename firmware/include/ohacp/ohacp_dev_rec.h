/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Recording state of the device core (opaque; part of ohacp_dev_t for static allocation).
 *
 * Data flow: the audio task captures into per-track staging frames and appends records to one
 * audio queue (ohacp_ring_t); the BLE task builds live messages from it. Segment changes travel
 * through the queue as boundary records so that every SEGMENT_ENDED / SEGMENT_STARTED event is
 * sent exactly between the audio of the two segments (spec 2.5, 4.4).
 *
 * SPOOL recordings (spec 5.4-5.6) additionally keep every captured frame in a RAM retention
 * store (ohacp_spool_t) until acknowledged; the audio queue then holds references to it, and
 * frames the live sender skips stay retained for catch-up (FETCH on channel 2).
 */
#ifndef OHACP_DEV_REC_H
#define OHACP_DEV_REC_H

#include <stdint.h>

#include "ohacp/ohacp_adpcm.h"
#include "ohacp/ohacp_archive.h"
#include "ohacp/ohacp_link.h"
#include "ohacp/ohacp_msg_recording.h"
#include "ohacp/ohacp_msg_storage.h"
#include "ohacp/ohacp_ring.h"
#include "ohacp/ohacp_spool.h"
#include "ohacp_config.h"

#define OHACP_DEV_TRACKS     2u   /* 1.0 uses tracks 0 and 1 */
#define OHACP_DEV_HEAD_GAPS  4u
#define OHACP_DEV_SEGQ       4u
#define OHACP_DEV_POST_MAX   40u
#define OHACP_TIME_UNKNOWN   UINT64_MAX
#define OHACP_DEV_NO_SLOT    0xFFu

#if OHACP_CFG_SPOOL_BYTES > 65535
#error "ohacp_config.h: OHACP_CFG_SPOOL_BYTES must be at most 65535"
#endif
#if OHACP_CFG_SPOOL_BYTES > 0 && (OHACP_CFG_SPOOL_RECORDINGS < 1 || OHACP_CFG_SPOOL_RECORDINGS > 4 || \
                                  OHACP_CFG_SPOOL_SEGMENTS < 1)
#error "ohacp_config.h: OHACP_CFG_SPOOL_RECORDINGS must be 1-4, OHACP_CFG_SPOOL_SEGMENTS >= 1"
#endif
#define OHACP_DEV_SPOOL (OHACP_CFG_SPOOL_BYTES > 0)
#define OHACP_DEV_SREC_N (OHACP_DEV_SPOOL ? OHACP_CFG_SPOOL_RECORDINGS : 1)
#define OHACP_DEV_SSEG_N (OHACP_DEV_SPOOL ? OHACP_CFG_SPOOL_SEGMENTS : 1)
/* Offline recording (ARCHIVE, ADR-0010): the RAM retention store is its write buffer, so it
 * needs SPOOL. ARCHIVE recordings share the recording table with SPOOL ones (at most
 * OHACP_DEV_SREC_N recordings on the device at once, flash included). */
#define OHACP_DEV_ARCHIVE (OHACP_CFG_ARCHIVE && OHACP_CFG_ARCHIVE_MAX_SECTORS > 0 && OHACP_DEV_SPOOL)
/* Capture policy (spec 5.9): records without the app connected, so only with SPOOL / ARCHIVE. */
#define OHACP_DEV_AUTO (OHACP_CFG_AUTO_CAPTURE && OHACP_DEV_SPOOL)
#include "ohacp/ohacp_config_check.h"
#define OHACP_DEV_ARC_ON     0x01u /* ARCHIVE recording: everything goes to flash */
#define OHACP_DEV_ARC_ACCESS 0x02u /* access set changed, not yet on flash */
#define OHACP_DEV_ARC_STOP   0x04u /* closed on flash (STOP written, or recovered at mount) */
#define OHACP_DEV_ARC_FULL   0x08u /* flash ran out: no more writes for this recording */
#define OHACP_DEV_ARC_DEL    0x10u /* deleted: invisible, flash erase pending (idle only) */
#define OHACP_DEV_ARC_ACKED  0x20u /* compact index only: ohacp_dev_srec_t.acked */
#define OHACP_DEV_ARC_SPLIT  0x40u /* compact index only: ohacp_dev_srec_t.split */
#define OHACP_DEV_ARC_NUMBER 0x80u /* number of the other party not yet on flash */
/* compact index only, in place of bits it does not need */
#define OHACP_DEV_IDX_LOCAL  0x01u /* ohacp_dev_srec_t.start_local */
#define OHACP_DEV_IDX_START  0x04u /* ohacp_dev_srec_t.start_due */

typedef struct {
    uint32_t seq;
    uint32_t count;
    uint8_t reason;
} ohacp_dev_gap_t;

/* A segment in compact form; the full descriptor is rebuilt from cfg when sent. */
typedef struct {
    uint16_t number;
    uint8_t reason;            /* OHACP_SEGSTART_* */
    uint8_t pref;              /* preference index it was chosen from (downgrade floor) */
    ohacp_stream_config_t cfg;
    uint32_t first_seq[OHACP_DEV_TRACKS];
    uint64_t anchor_us[OHACP_DEV_TRACKS];
    uint8_t anchor_valid;      /* bit per track */
} ohacp_dev_seg_t;

/* Work attached to one boundary record, done when the sender reaches it. */
typedef struct {
    uint8_t has_end;
    uint8_t end_reason;        /* OHACP_SEGEND_* */
    uint8_t has_start;
    ohacp_dev_seg_t start;
    uint8_t post_len;          /* deferred control messages: [len u8][message] ... */
    uint8_t post[OHACP_DEV_POST_MAX];
} ohacp_dev_transition_t;

/* A segment as kept for GET_RECORDING_INFO. */
typedef struct {
    ohacp_dev_seg_t seg;
    uint8_t ended;
    uint8_t end_reason;
    uint32_t end_seq[OHACP_DEV_TRACKS];
    uint8_t arc_written;       /* ARCHIVE: state last written to flash (0: none) */
} ohacp_dev_sseg_t;

/* A recording kept in the retention store (spool slot = index in ohacp_dev_rec_t.srec). */
typedef struct {
    uint8_t used;
    uint8_t active;            /* the recording of ohacp_dev_rec_t (capture may still run) */
    uint32_t id;
    uint8_t retention;
    uint8_t layout;            /* of the first segment */
    uint8_t access;            /* binding slots allowed to read it (spec 6.9) */
#if OHACP_CFG_TWS
    uint8_t split;             /* the other earbud has a part of it, too (spec 5.8) */
    uint8_t acked;             /* the client has everything of this part */
#endif
    uint32_t start_utc_s;      /* use ohacp_dev_clock_start() */
    uint8_t start_local;       /* seconds of device time: no date yet (ohacp_dev_clock.c) */
#if OHACP_DEV_ARCHIVE
    uint8_t start_due;         /* start_utc_s is newer than META on flash */
#endif
#if OHACP_CFG_CALL_NUMBER
    ohacp_call_number_t number;
#endif
    uint32_t old_ms;           /* duration of segments no longer kept */
    uint16_t nsegs_total;      /* segments opened so far */
    uint8_t seg_head, nsegs;   /* ring of the most recent segments */
    ohacp_dev_sseg_t segs[OHACP_DEV_SSEG_N];
    uint32_t end_seq[OHACP_DEV_TRACKS]; /* captured frames per track so far */
#if OHACP_DEV_ARCHIVE
    uint8_t arc;               /* OHACP_DEV_ARC_* */
    uint32_t arc_id;           /* flash recording id (0: not on flash yet) */
    uint32_t full_seq[OHACP_DEV_TRACKS]; /* ARC_FULL: first frame not written to flash */
#endif
} ohacp_dev_srec_t;

#if OHACP_DEV_ARCHIVE
/* A closed ARCHIVE recording kept only on flash (compact index, ADR-0010): the table entry above
 * is rebuilt from flash when a client reads it (GET_RECORDING_INFO, FETCH). */
typedef struct {
    uint32_t arc_id;           /* flash recording id; 0: free entry */
    uint32_t id;
    uint32_t start_utc_s;
    uint32_t duration_ms;
    uint32_t end_seq[OHACP_DEV_TRACKS];
    uint16_t segments;
    uint8_t layout;
    uint8_t access;
    uint8_t flags;             /* OHACP_DEV_ARC_ACCESS, _DEL, _ACKED, _SPLIT, OHACP_DEV_IDX_* */
} ohacp_dev_aidx_t;
#endif

/* The catch-up transfer in progress (spec 5.6 FETCH). */
typedef struct {
    uint8_t active;
    uint8_t finishing;         /* everything sent: FETCH_DONE after the last fragment */
    uint8_t handle;
    uint8_t session;
    uint8_t slot;
    uint32_t next[OHACP_DEV_TRACKS];
    uint32_t to[OHACP_DEV_TRACKS];
    uint32_t cursor[OHACP_DEV_TRACKS]; /* spool position to resume scanning from */
#if OHACP_DEV_ARCHIVE
    ohacp_archive_cursor_t fcur[OHACP_DEV_TRACKS]; /* flash position (ARCHIVE recordings) */
#endif
} ohacp_dev_fetch_t;

typedef struct {
    /* capture side (audio task) */
    uint32_t cap_seq;          /* next sequence number assigned at capture */
    uint32_t ovf_seq, ovf_count;   /* frames lost at capture, not yet queued as a gap */
    uint8_t ovf_reason;
    uint32_t anchor_ms;        /* when the last TIME_ANCHOR record was queued */
#if OHACP_CFG_PCM_INPUT
    uint16_t k;                /* samples already in the staging frame */
    uint8_t frame_valid;       /* staging frame is being encoded (began while attached) */
    ohacp_adpcm_state_t adpcm;
    uint64_t frame_t_us;       /* device time of the staging frame's first sample */
    uint8_t stage[OHACP_CFG_ENC_FRAME_MAX];
#endif
    uint32_t sp_gap_seq, sp_gap_count;  /* frames not retained, not yet in the spool */
    uint8_t sp_gap_reason;
    /* send side (BLE task) */
    uint32_t send_seq;         /* next sequence number to report on the live channel */
    uint32_t last_msg_seq;
    uint8_t msg_sent;          /* a message was sent since the last POSITION reset */
    uint8_t need_position;
    uint8_t ngaps;
    ohacp_dev_gap_t gaps[OHACP_DEV_HEAD_GAPS];
} ohacp_dev_track_t;

typedef struct {
    uint8_t state;             /* OHACP_RECSTATE_* */
    uint8_t id_left;           /* reserved identifiers from id_next (ohacp_dev_rec_id.c) */
    uint32_t id;
    uint32_t id_next;          /* 0: not known yet */
#if OHACP_CFG_CALL_NUMBER
    ohacp_call_number_t call_number; /* of the active call, from the platform */
    ohacp_call_number_t number;      /* of this recording: its first call */
    uint8_t number_closed;           /* the first call is over: no number any more */
#endif
    uint8_t retention;
    uint8_t flags;
    uint8_t npref;
    ohacp_stream_config_t prefs[OHACP_PREFS_MAX];
    uint8_t floor;             /* lowest preference index allowed (after downgrades) */
    uint16_t next_segment;
    uint8_t capturing;         /* capture segment open */
    ohacp_dev_seg_t cap;        /* segment being captured */
    uint8_t cap_tq;            /* transition that opened cap (anchors go there), or 0xFF */
    uint8_t send_valid;
    ohacp_dev_seg_t send;       /* segment whose audio is being sent */
    ohacp_dev_track_t tracks[OHACP_DEV_TRACKS];
    ohacp_dev_transition_t tq[OHACP_DEV_SEGQ];
    uint8_t tq_head, tq_len;
    uint8_t controller;        /* session id, 0 = none */
    uint8_t by_policy;         /* started by the capture policy (no controller timeout) */
    uint32_t no_ctl_since_ms;
    uint8_t congested;
    uint32_t congest_since_ms;
    uint8_t downgraded;
    uint32_t downgrade_ms;
    uint8_t buf_reported;      /* highest BUFFER_STATE threshold reported (0, 50, 75, 90) */
    uint8_t buf_overflow;
    uint8_t sp_overflow;       /* the retention store refused a frame since the last report */
    uint32_t buf_event_ms;
    uint8_t audio_on;          /* call audio is on the device */
    uint8_t rr;                /* round-robin track for the sender */
    ohacp_ring_t ring;
    uint8_t ring_buf[OHACP_CFG_AUDIO_RING_BYTES];
    uint8_t live_msg[OHACP_CFG_LIVE_MSG_MAX];   /* shared by live and catch-up messages */
    ohacp_frag_t live_frag;
    uint8_t live_active;
    /* retention (SPOOL) */
    uint8_t rslot;             /* srec slot of the current recording, or OHACP_DEV_NO_SLOT */
    ohacp_dev_srec_t srec[OHACP_DEV_SREC_N];
    ohacp_dev_fetch_t fetch;
    uint8_t next_handle;
    ohacp_frag_t bulk_frag;
    uint8_t bulk_active;
    ohacp_spool_t spool;
    uint8_t spool_buf[OHACP_DEV_SPOOL ? OHACP_CFG_SPOOL_BYTES : 1];
#if OHACP_DEV_AUTO
    uint8_t policy_on;         /* SET_CAPTURE_POLICY: record every call */
    uint8_t auto_wait;         /* this call is to be recorded but could not start yet */
    uint8_t auto_done;         /* a recording ended during this call: no other starts by itself */
    ohacp_start_req_t policy;
#endif
#if OHACP_DEV_ARCHIVE
    ohacp_archive_t arc;       /* flash log (mounted at ohacp_dev_init) */
    ohacp_dev_aidx_t aidx[OHACP_CFG_ARCHIVE_RECORDINGS]; /* closed recordings on flash only */
    uint8_t arc_ready;         /* mounted: OFFLINE may be declared */
    uint8_t arc_full;          /* STORAGE_STATE "full" was reported */
    uint8_t arc_freed;         /* space was freed since the last STORAGE_STATE */
    uint32_t arc_pos;          /* retention store position the flash writer resumes from */
    uint32_t arc_poll_ms;      /* last ohacp_dev_archive_poll() */
#endif
} ohacp_dev_rec_t;

#endif /* OHACP_DEV_REC_H */
