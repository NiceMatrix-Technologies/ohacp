/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Internal interfaces between the device core files. Not part of the public API. */
#ifndef OHACP_DEV_PRIV_H
#define OHACP_DEV_PRIV_H

#include "ohacp/ohacp_control.h"
#include "ohacp/ohacp_dev.h"
#include "ohacp/ohacp_msg_storage.h"
#include "ohacp/ohacp_wire.h"

#define OHACP_DEV_BIND_TIMEOUT_MS   30000u
#define OHACP_DEV_LOCK_MS           30000u
#define OHACP_DEV_AUTH_FAILS_LOCK   5u
#define OHACP_DEV_REQ_FAILS_END     3u
#define OHACP_DEV_UNAUTH_PER_S      10u

uint32_t ohacp_dev_now(const ohacp_dev_t *d);

/* ---- control transmit queue (ohacp_dev_tx.c) ---- */
void ohacp_dev_txq_reset(ohacp_dev_t *d);
/*
 * Opens a writer on the free tail of the queue (at most OHACP_DEV_TX_MAX bytes). Returns 0 if
 * the queue has no room for even a header; the message is then dropped (the client times out).
 */
int ohacp_dev_ctl_begin(ohacp_dev_t *d, ohacp_wr_t *w);
/* Queues what was written; a writer that overflowed is discarded. */
void ohacp_dev_ctl_commit(ohacp_dev_t *d, const ohacp_wr_t *w);
/* Response with an optional body (status OK / ACCEPTED, or a body required by the spec). */
void ohacp_dev_respond(ohacp_dev_t *d, const ohacp_req_t *q, uint8_t status, const uint8_t *body,
                       size_t body_len);
void ohacp_dev_event(ohacp_dev_t *d, uint8_t code, uint8_t session, const uint8_t *body,
                     size_t body_len);

/* ---- security (security/ohacp_dev_bind.c, security/ohacp_dev_auth.c) ---- */
void ohacp_dev_bindings_load(ohacp_dev_t *d);
void ohacp_dev_bind_request(ohacp_dev_t *d, const ohacp_req_t *q);
void ohacp_dev_bind_poll(ohacp_dev_t *d, uint32_t now);
void ohacp_dev_bind_cancel(ohacp_dev_t *d);
void ohacp_dev_unbind(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s);
void ohacp_dev_auth_challenge(ohacp_dev_t *d, const ohacp_req_t *q);
void ohacp_dev_auth_prove(ohacp_dev_t *d, const ohacp_req_t *q);
/*
 * Authenticates a request with session != 0 (spec 6.5). Returns the session, or NULL after
 * responding with the failure status itself.
 */
ohacp_dev_session_t *ohacp_dev_auth_request(ohacp_dev_t *d, const ohacp_req_t *q, const uint8_t *msg,
                                            size_t len);
/* Ends a session and announces it with SESSION_ENDED (reason OHACP_SESSEND_*). */
void ohacp_dev_session_end(ohacp_dev_t *d, ohacp_dev_session_t *s, uint8_t reason);
void ohacp_dev_sessions_drop(ohacp_dev_t *d);   /* link lost: no events */
void ohacp_dev_auth_poll(ohacp_dev_t *d, uint32_t now);

/* One complete message on the control channel (ohacp_dev_dispatch.c). */
void ohacp_dev_request(ohacp_dev_t *d, const uint8_t *msg, size_t len);

/* ---- control handlers (ohacp_dev_ctl.c) ---- */
void ohacp_dev_hello(ohacp_dev_t *d, const ohacp_req_t *q);
void ohacp_dev_get_caps(ohacp_dev_t *d, const ohacp_req_t *q);
void ohacp_dev_get_status(ohacp_dev_t *d, const ohacp_req_t *q, const ohacp_dev_session_t *s);
/*
 * Checks the TLV part of a request body (from offset fixed_len) against the TLV numbers the
 * opcode understands. Returns 1 if the request may proceed; otherwise it has already responded
 * (INVALID_PARAM for a short or malformed body, UNSUPPORTED for an unknown critical TLV).
 */
int ohacp_dev_check_body(ohacp_dev_t *d, const ohacp_req_t *q, size_t fixed_len,
                         const uint8_t *known, size_t nknown);

/* ---- recording: shared helpers ---- */
#define OHACP_DEV_NO_REASON 0xFFu
#define OHACP_DEV_PACK_WINDOW_MS   100u
#define OHACP_DEV_ANCHOR_EVERY_MS  10000u
#define OHACP_DEV_DOWNGRADE_GAP_MS 10000u
#define OHACP_DEV_NO_CTL_STOP_MS   600000u
#define OHACP_DEV_STARTED_WAIT_MS  200u

void ohacp_dev_lock(ohacp_dev_t *d);
void ohacp_dev_unlock(ohacp_dev_t *d);
uint64_t ohacp_dev_now_us(const ohacp_dev_t *d);
ohacp_dev_session_t *ohacp_dev_session_by_id(ohacp_dev_t *d, uint8_t id);

/* ---- audio queue records (core/ohacp_dev_queue.c) ----
 * [type << 4 | track][reason][len or count u16][t_ms u16] + payload.
 * FRAME: len = payload bytes (one encoded frame, one sequence number).
 * GAP: count sequence numbers, reason OHACP_GAP_*. ANCHOR: 8-byte device time of the next frame.
 * BOUNDARY: segment transition (tq). TOMB: already sent, skipped and later freed. */
#define OHACP_QREC_HDR      6u
#define OHACP_QREC_FRAME    0u
#define OHACP_QREC_GAP      1u
#define OHACP_QREC_ANCHOR   2u
#define OHACP_QREC_BOUNDARY 3u
#define OHACP_QREC_TOMB     4u

typedef struct {
    uint8_t type, track, reason;
    uint16_t len;      /* payload length (FRAME, ANCHOR) or gap count (GAP) */
    uint16_t t_ms;
    uint16_t off;      /* logical offset of the header in the ring */
} ohacp_qrec_t;

int ohacp_dev_q_put(ohacp_dev_t *d, uint8_t type, uint8_t track, uint8_t reason, uint16_t len,
                    const uint8_t *payload, uint16_t plen);
/* Reads the record at logical offset off; returns its total size, 0 past the end. */
uint16_t ohacp_dev_q_read(const ohacp_dev_t *d, uint16_t off, ohacp_qrec_t *out);
void ohacp_dev_q_tomb(ohacp_dev_t *d, const ohacp_qrec_t *r);
void ohacp_dev_q_pop_tombs(ohacp_dev_t *d);
/* Adds [seq, seq+count) to a track's head gaps (merging contiguous ranges). */
void ohacp_dev_headgap_add(ohacp_dev_t *d, uint8_t track, uint32_t seq, uint32_t count,
                           uint8_t reason);
/* Sequence number of the first record of a track still in the queue. */
uint32_t ohacp_dev_track_qseq(const ohacp_dev_t *d, uint8_t track);
/* Drops track records up to and including the first FRAME (or every record when all = 1)
 * before the first boundary, turning them into head gaps (FRAMEs with reason). Returns frames. */
uint32_t ohacp_dev_q_drop(ohacp_dev_t *d, uint8_t track, int all, uint8_t reason);
/* Flushes capture-side pending gaps into the queue (returns 0 if no room). */
int ohacp_dev_flush_capture_gap(ohacp_dev_t *d, uint8_t track);

/* ---- configurations (core/ohacp_dev_seg_cfg.c) and segments (core/ohacp_dev_seg.c) ---- */
uint8_t ohacp_dev_layout_tracks(uint8_t layout);
/* Opus / Speex: variable frame size (length-prefixed in messages). */
int ohacp_dev_codec_variable(uint8_t codec);
uint8_t ohacp_dev_track_source(uint8_t layout, uint8_t track);
int ohacp_dev_cfg_feasible(const ohacp_dev_t *d, const ohacp_stream_config_t *c, int need_call);
/* First feasible preference index >= from, or -1. */
int ohacp_dev_pick_pref(const ohacp_dev_t *d, uint8_t from, int need_call);
void ohacp_dev_seg_desc(const ohacp_dev_t *d, const ohacp_dev_seg_t *s, ohacp_segment_started_t *out);
void ohacp_dev_write_seg_started(const ohacp_dev_t *d, const ohacp_dev_seg_t *s, ohacp_wr_t *w);
/*
 * Ends the capture segment (end_reason, or OHACP_DEV_NO_REASON) and/or opens a new one
 * (start_reason with preference pref, or OHACP_DEV_NO_REASON). post: control messages to send
 * right after the transition's events ([len u8][message]...), may be NULL. Lock held.
 */
void ohacp_dev_seg_switch(ohacp_dev_t *d, uint8_t end_reason, uint8_t start_reason, uint8_t pref,
                          const uint8_t *post, uint8_t post_len);
void ohacp_dev_attach(ohacp_dev_t *d, uint8_t session);
void ohacp_dev_detach(ohacp_dev_t *d);

/* ---- recording control (core/ohacp_dev_rec.c) ---- */
void ohacp_dev_rec_init(ohacp_dev_t *d);
void ohacp_dev_start_recording(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s);
void ohacp_dev_stop_recording(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s);
void ohacp_dev_set_stream_config(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s);
void ohacp_dev_acquire_control(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s);
void ohacp_dev_release_control(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s);
void ohacp_dev_time_sync(ohacp_dev_t *d, const ohacp_req_t *q);
void ohacp_dev_rec_call_changed(ohacp_dev_t *d, const ohacp_call_state_t *old);
void ohacp_dev_rec_session_gone(ohacp_dev_t *d, uint8_t session, int notify);
void ohacp_dev_rec_poll(ohacp_dev_t *d, uint32_t now);
void ohacp_dev_rec_state_event(ohacp_dev_t *d, uint8_t reason);
void ohacp_dev_downgrade(ohacp_dev_t *d);
void ohacp_dev_control_event(ohacp_dev_t *d);
int ohacp_dev_audio_on(const ohacp_call_state_t *c);
/* Ends the recording: SEGMENT_ENDED (if capturing), then RECORDING_STATE and the OK response
 * to q (if not NULL), in that order. */
void ohacp_dev_rec_finish(ohacp_dev_t *d, uint8_t end_reason, uint8_t state_reason,
                          const ohacp_req_t *q);

/* count frames of a source were lost before they reached the capture side. */
void ohacp_dev_capture_lost(ohacp_dev_t *d, uint8_t source, uint32_t count, uint8_t reason);

/* ---- retained recordings (core/ohacp_dev_store.c, ohacp_dev_store_req.c, ohacp_dev_fetch.c) ----
 * Internal gap reason: frames the live sender skips because they are retained for catch-up;
 * they are not reported on the live channel (spec 5.4). */
#define OHACP_DEV_GAP_SKIP 0xFEu
/* FRAME queue record whose payload is the u32 spool position of the frame. */
#define OHACP_QREF 1u

void ohacp_dev_store_init(ohacp_dev_t *d);
/* A free table entry (ARCHIVE: a closed recording may move to the compact index), or -1. */
int ohacp_dev_store_free_slot(ohacp_dev_t *d);
int ohacp_dev_store_create(ohacp_dev_t *d);
/* Table entry of the recording being captured, or NULL (LIVE or none). */
ohacp_dev_srec_t *ohacp_dev_store_cur(ohacp_dev_t *d);
void ohacp_dev_store_seg_open(ohacp_dev_t *d);
void ohacp_dev_store_seg_close(ohacp_dev_t *d, uint8_t end_reason);
void ohacp_dev_store_anchor(ohacp_dev_t *d, uint8_t t, uint64_t t_us);
int ohacp_dev_store_flush_gap(ohacp_dev_t *d, uint8_t t);
int ohacp_dev_store_frame(ohacp_dev_t *d, uint8_t t, uint32_t seq, const uint8_t *frame,
                          uint16_t len, uint8_t lost_reason, uint32_t *pos);
void ohacp_dev_store_finish(ohacp_dev_t *d);
void ohacp_dev_store_gc(ohacp_dev_t *d);
int ohacp_dev_store_access(const ohacp_dev_t *d, const ohacp_dev_srec_t *e,
                           const ohacp_dev_session_t *s);
ohacp_dev_srec_t *ohacp_dev_store_find(ohacp_dev_t *d, uint32_t id, const ohacp_dev_session_t *s);
/* Status when ohacp_dev_store_find found nothing: BUSY for a recording that exists on flash but
 * cannot be opened now (every table entry is in use), or that goes on here in a moment after an
 * earbud role switch, else NOT_FOUND. */
uint8_t ohacp_dev_store_missing(const ohacp_dev_t *d, uint32_t id, const ohacp_dev_session_t *s);
uint32_t ohacp_dev_store_seg_ms(const ohacp_dev_sseg_t *g, uint32_t open_end);
uint32_t ohacp_dev_store_duration_ms(const ohacp_dev_t *d, const ohacp_dev_srec_t *e);
void ohacp_dev_store_delete(ohacp_dev_t *d, uint8_t slot);
/* Releases the acknowledged frames of a table entry (spec 5.5). */
void ohacp_dev_store_release(ohacp_dev_t *d, uint8_t slot, const ohacp_ack_commit_t *a);
void ohacp_dev_store_binding_removed(ohacp_dev_t *d, uint8_t bslot, uint8_t state_reason);

/* Visible to requests (ARCHIVE: not deleted). */
int ohacp_dev_store_visible(const ohacp_dev_srec_t *e);
/* Changes the access set (ARCHIVE: the flash copy follows). */
void ohacp_dev_store_set_access(ohacp_dev_srec_t *e, uint8_t access);
/* One GET_RECORDING_INFO segment record; 0 if it does not fit with reserve bytes left. */
int ohacp_dev_info_seg(ohacp_dev_t *d, const ohacp_dev_srec_t *e, const ohacp_dev_sseg_t *g,
                       ohacp_wr_t *w, size_t reserve);
const ohacp_dev_sseg_t *ohacp_dev_fetch_seg_of(const ohacp_dev_srec_t *e, uint8_t t, uint32_t seq);
size_t ohacp_dev_fetch_gap(ohacp_dev_t *d, uint8_t t, uint8_t reason, uint32_t count);
/* The same up to `end` for frames not stored here; reason unless they are not this earbud's. */
#if OHACP_CFG_TWS && OHACP_DEV_SPOOL /* ohacp_dev_tws_part.c */
size_t ohacp_dev_fetch_lost(ohacp_dev_t *d, uint8_t t, uint8_t reason, uint32_t end);
#else
#define ohacp_dev_fetch_lost(d, t, reason, end) ohacp_dev_fetch_gap(d, t, reason, (end) - (d)->rec.fetch.next[t])
#endif

/* ---- starting recordings (ohacp_dev_rec.c) and the capture policy (ohacp_dev_auto.c) ---- */
/* OK, or why a recording with this retention cannot start now (UNSUPPORTED, STORAGE_FULL,
 * NO_RESOURCES, BUSY). */
int ohacp_dev_rec_admit(ohacp_dev_t *d, uint8_t retention);
/* Opens an admitted recording; controller 0: started by the device. Returns the chosen
 * preference, or <0 if none is supported now. */
int ohacp_dev_rec_open(ohacp_dev_t *d, const ohacp_start_req_t *req, uint8_t controller);
/* The same without choosing: capturing 1 opens the first segment now, 0 waits for call audio. */
void ohacp_dev_rec_begin(ohacp_dev_t *d, const ohacp_start_req_t *req, uint8_t controller, int capturing);
void ohacp_dev_rec_first_segment(ohacp_dev_t *d, int chosen);
/* Recording identifiers (ohacp_dev_rec_id.c): the stored counter, the call state changed, the next one. */
void ohacp_dev_rec_id_load(ohacp_dev_t *d);
void ohacp_dev_rec_id_call(ohacp_dev_t *d);
uint32_t ohacp_dev_rec_id_new(ohacp_dev_t *d);
/* Date and time (ohacp_dev_clock.c): the recording starts now; its start in UTC, 0 if unknown; the time. */
void ohacp_dev_clock_stamp(ohacp_dev_t *d, ohacp_dev_srec_t *e);
uint32_t ohacp_dev_clock_start(const ohacp_dev_srec_t *e);
void ohacp_dev_clock_set(ohacp_dev_t *d, uint64_t utc_us);
#if OHACP_CFG_CALL_NUMBER /* ohacp_dev_number.c */
void ohacp_dev_number_start(ohacp_dev_t *d);               /* a new recording has none yet */
void ohacp_dev_number_poll(ohacp_dev_t *d);                /* the recording gets the call's number */
void ohacp_dev_number_call(ohacp_dev_t *d);                /* the call state changed */
void ohacp_dev_number_stored(ohacp_dev_t *d);              /* a table entry was created for the recording */
void ohacp_dev_number_tell(ohacp_dev_t *d, uint8_t only);  /* CALL_NUMBER event; only: this session, 0 all */
size_t ohacp_dev_number_info(ohacp_dev_session_t *s, const ohacp_dev_srec_t *e, uint8_t *buf, size_t cap);
size_t ohacp_dev_number_put(const ohacp_call_number_t *n, uint8_t *out); /* flash and earbud link */
void ohacp_dev_number_get(ohacp_call_number_t *n, const uint8_t *in, size_t len);
#else
#define ohacp_dev_number_start(d)            ((void)0)
#define ohacp_dev_number_poll(d)             ((void)0)
#define ohacp_dev_number_call(d)             ((void)0)
#define ohacp_dev_number_stored(d)           ((void)0)
#define ohacp_dev_number_tell(d, only)       ((void)0)
#define ohacp_dev_number_info(s, e, buf, cap) ((size_t)0)
#endif
#if OHACP_CFG_NOISE_CONTROL /* ohacp_dev_noise.c */
int ohacp_dev_noise_available(const ohacp_dev_t *d);
void ohacp_dev_noise_load(ohacp_dev_t *d);
void ohacp_dev_noise_clear(ohacp_dev_t *d);
void ohacp_dev_noise_poll(ohacp_dev_t *d);
void ohacp_dev_noise_call(ohacp_dev_t *d, uint8_t state);
void ohacp_dev_get_noise(ohacp_dev_t *d, const ohacp_req_t *q);
void ohacp_dev_set_noise(ohacp_dev_t *d, const ohacp_req_t *q);
void ohacp_dev_nr_uplink(ohacp_dev_t *d, int16_t *pcm, size_t n, uint32_t rate_hz); /* noise_audio.c */
void ohacp_dev_nr_overrun(ohacp_dev_t *d);
#if OHACP_DEV_ANC_ENGINE /* ohacp_dev_noise_audio.c */
void ohacp_dev_anc_init(ohacp_dev_t *d);
void ohacp_dev_anc_apply(ohacp_dev_t *d);
void ohacp_dev_anc_check(ohacp_dev_t *d);
#endif
#else
#define ohacp_dev_noise_available(d) 0
#define ohacp_dev_noise_load(d)      ((void)0)
#define ohacp_dev_noise_clear(d)     ((void)0)
#define ohacp_dev_noise_poll(d)      ((void)0)
#define ohacp_dev_noise_call(d, s)   ((void)0)
#define ohacp_dev_nr_uplink(d, p, n, r) ((void)0)
#define ohacp_dev_nr_overrun(d)      ((void)0)
#endif
#if OHACP_CFG_ANC_DEBUG /* ohacp_dev_anc_load.c (spec 3.13) */
int ohacp_dev_debug_available(const ohacp_dev_t *d);
void ohacp_dev_anc_load(ohacp_dev_t *d, const ohacp_req_t *q, const ohacp_dev_session_t *s);
/* The loaded parameters if they stand in for this level (0: the default level), else NULL. */
const ohacp_anc_params_t *ohacp_dev_anc_loaded(const ohacp_dev_t *d, uint8_t listen, uint8_t level);
void ohacp_dev_anc_loaded_cap(const ohacp_dev_t *d, ohacp_noise_cap_t *c);
#endif
#if OHACP_DEV_ANC_MEASURE /* ohacp_dev_measure.c */
int ohacp_dev_measure_available(const ohacp_dev_t *d);
void ohacp_dev_anc_measure(ohacp_dev_t *d, const ohacp_req_t *q, const ohacp_dev_session_t *s);
int16_t ohacp_dev_measure_sample(ohacp_dev_t *d, int16_t ref, int16_t err, int16_t music);
/* Ends a running measurement; nothing happens if there is none. */
void ohacp_dev_measure_stop(ohacp_dev_t *d, uint8_t end_reason, uint8_t state_reason, const ohacp_req_t *q);
void ohacp_dev_measure_poll(ohacp_dev_t *d, uint32_t now);
#define ohacp_dev_measuring(d) ((d)->debug.on)
/* Session that hears of the running recording: 0 all; a measurement only concerns the binding that asked
 * for it (-1: not connected now). */
int ohacp_dev_rec_audience(const ohacp_dev_t *d);
#else
#define ohacp_dev_measure_stop(d, end, state, q) ((void)0)
#define ohacp_dev_measure_poll(d, now)           ((void)0)
#define ohacp_dev_measuring(d)                   0
#define ohacp_dev_rec_audience(d)                0
#endif
#if OHACP_CFG_RECORDING_NOTICE /* ohacp_dev_notice.c (BLE task), ohacp_dev_notice_audio.c */
int ohacp_dev_notice_available(const ohacp_dev_t *d);
void ohacp_dev_notice_load(ohacp_dev_t *d);
void ohacp_dev_notice_clear(ohacp_dev_t *d);
void ohacp_dev_notice_poll(ohacp_dev_t *d);
void ohacp_dev_notice_call(ohacp_dev_t *d, uint8_t state);
/* A capture segment opened (under the device lock): arms the notice for a call recording. */
void ohacp_dev_notice_seg_start(ohacp_dev_t *d);
void ohacp_dev_get_notice(ohacp_dev_t *d, const ohacp_req_t *q);
void ohacp_dev_set_notice(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s);
void ohacp_dev_write_notice(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s);
uint32_t ohacp_dev_notice_max_bytes(const ohacp_dev_t *d);
int ohacp_dev_notice_store(ohacp_dev_t *d);
void ohacp_dev_notice_use_clip(ohacp_dev_t *d, uint32_t bytes, uint32_t crc, const uint8_t *lang, uint8_t lang_len);
void ohacp_dev_notice_uplink(ohacp_dev_t *d, int16_t *pcm, size_t n, uint32_t rate_hz);
void ohacp_dev_notice_downlink(ohacp_dev_t *d, int16_t *pcm, size_t n, uint32_t rate_hz);
#else
#define ohacp_dev_notice_available(d) 0
#define ohacp_dev_notice_load(d)      ((void)0)
#define ohacp_dev_notice_clear(d)     ((void)0)
#define ohacp_dev_notice_poll(d)      ((void)0)
#define ohacp_dev_notice_call(d, s)   ((void)0)
#define ohacp_dev_notice_seg_start(d) ((void)0)
#define ohacp_dev_notice_uplink(d, p, n, r)   ((void)0)
#define ohacp_dev_notice_downlink(d, p, n, r) ((void)0)
#endif
#if OHACP_CFG_SETTINGS /* ohacp_dev_settings.c */
int ohacp_dev_settings_available(const ohacp_dev_t *d);
void ohacp_dev_get_settings(ohacp_dev_t *d, const ohacp_req_t *q);
void ohacp_dev_set_setting(ohacp_dev_t *d, const ohacp_req_t *q, const ohacp_dev_session_t *s);
void ohacp_dev_action(ohacp_dev_t *d, const ohacp_req_t *q, const ohacp_dev_session_t *s);
void ohacp_dev_state_tlv(const ohacp_dev_t *d, ohacp_wr_t *w);
void ohacp_dev_settings_poll(ohacp_dev_t *d);
void ohacp_dev_settings_write(ohacp_dev_t *d, ohacp_wr_t *w); /* every value, for the other earbud */
int ohacp_dev_settings_sync(ohacp_dev_t *d, const uint8_t *p, size_t len);
#else
#define ohacp_dev_settings_available(d) 0
#define ohacp_dev_state_tlv(d, w)       ((void)0)
#define ohacp_dev_settings_poll(d)      ((void)0)
#endif
#if OHACP_CFG_TWS /* ohacp_dev_tws.c, _tws_sync.c, _tws_rec.c, _tws_switch.c, _tws_part.c (ADR-0017) */
#define OHACP_DEV_TWS_BINDINGS 0u /* items kept the same on both earbuds */
#define OHACP_DEV_TWS_POLICY   1u
#define OHACP_DEV_TWS_NOISE    2u
#define OHACP_DEV_TWS_NOTICE   3u
#define OHACP_DEV_TWS_SETTINGS 4u
void ohacp_dev_tws_load(ohacp_dev_t *d);
void ohacp_dev_tws_poll(ohacp_dev_t *d, uint32_t now);
void ohacp_dev_tws_send_rec(ohacp_dev_t *d);
void ohacp_dev_tws_send_item(ohacp_dev_t *d, uint8_t item);
/* Items (bit per item) were changed on this earbud: by its client or by the wearer. */
void ohacp_dev_tws_changed(ohacp_dev_t *d, uint8_t items);
void ohacp_dev_tws_item_write(ohacp_dev_t *d, uint8_t item, ohacp_wr_t *w);
void ohacp_dev_tws_item_read(ohacp_dev_t *d, uint8_t item, uint16_t ver, const uint8_t *p, size_t len);
uint16_t ohacp_dev_tws_item_sum(ohacp_dev_t *d, uint8_t item);
int ohacp_dev_tws_item_newer(ohacp_dev_t *d, uint8_t item, uint16_t ver, uint16_t s);
void ohacp_dev_tws_rec_poll(ohacp_dev_t *d, uint32_t now);
void ohacp_dev_tws_rec_write(ohacp_dev_t *d, ohacp_wr_t *w);
int ohacp_dev_tws_rec_read(ohacp_dev_t *d, const uint8_t *p, size_t len);
/* The recording is over for this earbud. */
void ohacp_dev_tws_finish_here(ohacp_dev_t *d);
void ohacp_dev_tws_hand_over(ohacp_dev_t *d);
void ohacp_dev_tws_take_over(ohacp_dev_t *d);
/* Call audio came (on) or left. 1: nothing else to do for recordings. */
int ohacp_dev_tws_call(ohacp_dev_t *d, int on);
/* Secondary: the other earbud is recording a call. */
int ohacp_dev_tws_call_elsewhere(const ohacp_dev_t *d);
/* New primary: the call is on its way here. */
#define ohacp_dev_tws_resuming(d) ((d)->tws.resume)
/* A client (binding slot) acknowledged or deleted: told to the other earbud, which applies it to its
 * part of the recording if that client may read it. */
#if OHACP_DEV_SPOOL
void ohacp_dev_tws_acked(ohacp_dev_t *d, uint8_t slot, const uint8_t *body, size_t len);
void ohacp_dev_tws_deleted(ohacp_dev_t *d, uint8_t slot, uint32_t id);
void ohacp_dev_tws_part_acked(ohacp_dev_t *d, uint8_t slot, const uint8_t *body, size_t len);
void ohacp_dev_tws_part_deleted(ohacp_dev_t *d, uint8_t slot, uint32_t id);
#else /* LIVE only: no earbud keeps anything */
#define ohacp_dev_tws_acked(d, slot, body, len) ((void)0)
#define ohacp_dev_tws_deleted(d, slot, id)      ((void)0)
#endif
/* security/ohacp_dev_bind.c: the stored record of a slot (all zero: unused); takes over every
 * record of the other earbud, 0 or -1 if some could not be stored. */
void ohacp_dev_binding_rec(const ohacp_dev_t *d, uint8_t slot, uint8_t rec[OHACP_BINDING_REC_LEN]);
int ohacp_dev_bindings_sync(ohacp_dev_t *d, const uint8_t *recs);
#if OHACP_CFG_NOISE_CONTROL
int ohacp_dev_noise_sync(ohacp_dev_t *d, uint8_t listen, uint8_t level, uint8_t uplink_nr);
#else
#define ohacp_dev_noise_sync(d, l, v, n) 0
#endif
#if OHACP_CFG_RECORDING_NOTICE
int ohacp_dev_notice_sync(ohacp_dev_t *d, uint8_t on);
#else
#define ohacp_dev_notice_sync(d, on) 0
#endif
#define ohacp_dev_is_secondary(d) ((d)->tws.role == OHACP_TWS_SECONDARY)
#else
#define ohacp_dev_tws_load(d)            ((void)0)
#define ohacp_dev_tws_poll(d, now)       ((void)0)
#define ohacp_dev_tws_send_rec(d) ((void)0)
#define ohacp_dev_tws_changed(d, items)  ((void)0)
#define ohacp_dev_tws_call(d, on)        0
#define ohacp_dev_tws_call_elsewhere(d)  0
#define ohacp_dev_tws_resuming(d)        0
#define ohacp_dev_is_secondary(d)        0
#endif
int ohacp_dev_auto_available(const ohacp_dev_t *d);
void ohacp_dev_policy_load(ohacp_dev_t *d);
void ohacp_dev_policy_clear(ohacp_dev_t *d);
void ohacp_dev_policy_tlv(const ohacp_dev_t *d, ohacp_wr_t *w); /* of GET_STATUS */
/* The other earbud has a newer policy (stored blob, empty: none). -1: it could not be stored. */
int ohacp_dev_policy_sync(ohacp_dev_t *d, const uint8_t *p, size_t len);
void ohacp_dev_set_capture_policy(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s);
/* Call audio came to the device: starts the recording the policy asks for. */
void ohacp_dev_auto_call(ohacp_dev_t *d);
/* Tries again when it could not start at once. */
void ohacp_dev_auto_poll(ohacp_dev_t *d);
/* One recording per call (spec 5.9): a recording ended for this reason; the call state changed. */
#if OHACP_DEV_AUTO
void ohacp_dev_auto_ended(ohacp_dev_t *d, uint8_t state_reason);
void ohacp_dev_auto_call_state(ohacp_dev_t *d, uint8_t old_state);
#define ohacp_dev_auto_done(d)        ((d)->rec.auto_done)
#define ohacp_dev_auto_done_set(d, v) ((d)->rec.auto_done = (uint8_t)((v) != 0))
#else
#define ohacp_dev_auto_ended(d, state_reason)   ((void)0)
#define ohacp_dev_auto_call_state(d, old_state) ((void)0)
#define ohacp_dev_auto_done(d)                  0u
#define ohacp_dev_auto_done_set(d, v)           ((void)0)
#endif

/* ---- offline recording (ohacp_dev_archive*.c, ohacp_dev_fetch_arc.c; ADR-0010) ---- */
#define OHACP_DEV_ARC_SEG_LEN (10u + 12u * OHACP_DEV_TRACKS + 1u + 4u * OHACP_DEV_TRACKS)
void ohacp_dev_archive_mount(ohacp_dev_t *d);
void ohacp_dev_archive_poll(ohacp_dev_t *d);
int ohacp_dev_archive_ready(const ohacp_dev_t *d);
#if OHACP_DEV_ARCHIVE
size_t ohacp_dev_arc_meta(const ohacp_dev_t *d, const ohacp_dev_srec_t *e, uint8_t *out);
size_t ohacp_dev_arc_access(const ohacp_dev_t *d, const ohacp_dev_srec_t *e, uint8_t *out);
size_t ohacp_dev_arc_access_bits(const ohacp_dev_t *d, uint8_t access, uint8_t *out);
int ohacp_dev_archive_rebuild(ohacp_dev_t *d, ohacp_dev_srec_t *e, uint32_t arc_id);
/* Compact index of closed recordings (ohacp_dev_archive_idx.c). */
int ohacp_dev_idx_visible(const ohacp_dev_aidx_t *x);
int ohacp_dev_idx_readable(const ohacp_dev_aidx_t *x, const ohacp_dev_session_t *s);
int ohacp_dev_idx_demote(ohacp_dev_t *d, uint8_t slot);
int ohacp_dev_idx_make_slot(ohacp_dev_t *d);
int ohacp_dev_idx_find(const ohacp_dev_t *d, uint32_t id, const ohacp_dev_session_t *s);
ohacp_dev_srec_t *ohacp_dev_idx_promote(ohacp_dev_t *d, int i);
void ohacp_dev_idx_entry(const ohacp_dev_t *d, const ohacp_dev_aidx_t *x, ohacp_rec_entry_t *out);
void ohacp_dev_idx_set_access(ohacp_dev_aidx_t *x, uint8_t access);
int ohacp_dev_idx_poll(ohacp_dev_t *d, int may_erase);
uint8_t ohacp_dev_arc_seg_state(const ohacp_dev_sseg_t *g);
size_t ohacp_dev_arc_seg_put(const ohacp_dev_sseg_t *g, uint8_t *out);
int ohacp_dev_arc_seg_get(const ohacp_arec_t *rec, const uint8_t *in, ohacp_dev_sseg_t *g);
void ohacp_dev_fetch_arc_start(ohacp_dev_t *d, const ohacp_dev_srec_t *e);
/* Deletes the oldest recording if room is needed (no app connected, erase allowed). 1 if so. */
int ohacp_dev_archive_room(ohacp_dev_t *d);
/* Flash is full while writing keep: frees the oldest other recording if an erase is allowed now.
 * 1: room is being made (retry later), 0: nothing can be freed (the recording is full). */
int ohacp_dev_archive_make_room(ohacp_dev_t *d, const ohacp_dev_srec_t *keep);
/* Recordings deleted to make room since the last factory reset (GET_STATUS STORAGE_LOST). */
uint32_t ohacp_dev_archive_lost(const ohacp_dev_t *d);
/* FETCH of track t where the RAM store has nothing before `end`; 0: nothing this poll. */
size_t ohacp_dev_fetch_arc(ohacp_dev_t *d, uint8_t t, const ohacp_dev_session_t *s, uint32_t end);
int ohacp_dev_info_arc(ohacp_dev_t *d, const ohacp_dev_srec_t *e, uint16_t from, uint16_t below,
                       ohacp_wr_t *w, size_t reserve, uint8_t *count);
#endif

/* Answers NOT_PERMITTED (and returns 0) without the STORAGE permission. */
int ohacp_dev_store_need_storage(ohacp_dev_t *d, const ohacp_req_t *q, const ohacp_dev_session_t *s);
void ohacp_dev_ack_commit(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s);
void ohacp_dev_list_recordings(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s);
void ohacp_dev_recording_info(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s);
void ohacp_dev_delete_recording(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s);
void ohacp_dev_grant_access(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s);

void ohacp_dev_fetch(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s);
void ohacp_dev_fetch_cancel(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s);
/* Ends the transfer of a slot with FETCH_DONE(status). */
void ohacp_dev_fetch_abort(ohacp_dev_t *d, uint8_t slot, uint8_t status);
void ohacp_dev_fetch_session_gone(ohacp_dev_t *d, uint8_t session);
void ohacp_dev_fetch_reset(ohacp_dev_t *d);
size_t ohacp_dev_bulk_next(ohacp_dev_t *d, uint8_t *out, size_t out_cap, uint8_t lseq);

/* ---- live sender (core/ohacp_dev_live.c) ---- */
size_t ohacp_dev_live_next(ohacp_dev_t *d, uint8_t *out, size_t out_cap, uint8_t lseq);
/* Encrypts the frames of the FRAMES message in live_msg (len bytes, header of pos bytes; var: each
 * frame has a length byte); seq is the first one's. BLE task only, without the lock. */
void ohacp_dev_crypt_frames(ohacp_dev_t *d, const ohacp_dev_session_t *s, uint32_t id, uint8_t t,
                            uint32_t seq, int var, size_t pos, size_t len);
/* Transition at the front boundary record b (core/ohacp_dev_live_seg.c); returns 1 if done. */
int ohacp_dev_live_boundary(ohacp_dev_t *d, const ohacp_qrec_t *b);
void ohacp_dev_live_poll(ohacp_dev_t *d, uint32_t now);

#endif /* OHACP_DEV_PRIV_H */
