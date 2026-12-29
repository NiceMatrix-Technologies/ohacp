/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Device state of the call recording notice (spec 5.11, ADR-0015); part of ohacp_dev_t when
 * OHACP_CFG_RECORDING_NOTICE. */
#ifndef OHACP_DEV_NOTICE_H
#define OHACP_DEV_NOTICE_H

#include <stdint.h>

#include "ohacp/ohacp_adpcm.h"
#include "ohacp/ohacp_msg_notice.h"
#include "ohacp_config.h"

#define OHACP_DEV_NOTICE_IDLE    0u /* nothing to play in this call */
#define OHACP_DEV_NOTICE_ARMED   1u /* a call recording wants to start: waiting for the audio path */
#define OHACP_DEV_NOTICE_PLAYING 2u
#define OHACP_DEV_NOTICE_DONE    3u /* played or failed in this call */

/* One audio path's position in the notice (uplink: the other party; downlink: the wearer). */
typedef struct {
    uint32_t frame;              /* next frame to decode */
    uint16_t k;                  /* next sample in the frame (0 = load the frame first) */
    ohacp_adpcm_state_t st;
    int16_t prev, cur;           /* last two 8 kHz samples (16 kHz paths interpolate) */
    uint8_t half;                /* 16 kHz: the next output is the interpolated half step */
    uint16_t duck;               /* gain of the path's own audio, Q15 (ramps to half and back) */
    uint8_t own[OHACP_NOTICE_FRAME_BYTES]; /* downlink: its own copy of the frame */
} ohacp_dev_notice_cursor_t;

typedef struct {
    ohacp_notice_state_t st;     /* as reported (enabled, clip, language) */
    uint32_t clip_bytes;         /* 0 = no notice audio */
    uint8_t builtin;             /* the clip is cfg.notice_builtin */
    /* WRITE_NOTICE_AUDIO in progress */
    uint8_t w_active;
    uint32_t w_off, w_total, w_crc;
    uint8_t w_lang_len;
    uint8_t w_lang[OHACP_NOTICE_LANG_MAX];
    /* playback: the BLE task (poll) prefetches frames into the ring, the audio task plays them */
    volatile uint8_t phase;      /* OHACP_DEV_NOTICE_* */
    uint8_t played_call;         /* the notice ran (or failed) in this call */
    uint32_t arm_ms;
    uint32_t recording_id;
    uint32_t fetch_off;          /* next clip byte to prefetch */
    uint32_t frames;             /* frames in the clip */
    volatile uint32_t produced;  /* frames in the ring so far */
    uint8_t ring[OHACP_CFG_NOTICE_FRAMES][OHACP_NOTICE_FRAME_BYTES];
    ohacp_dev_notice_cursor_t up, dn;
    volatile uint8_t result;     /* OHACP_NOTICE_* to report */
    volatile uint8_t report;     /* NOTICE_STATE to send from poll */
} ohacp_dev_notice_t;

#endif /* OHACP_DEV_NOTICE_H */
