/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Call recording notice (spec 5.11, ADR-0015): NOTICE_CAP, the notice state of
 * GET_RECORDING_NOTICE / SET_RECORDING_NOTICE, the WRITE_NOTICE_AUDIO chunk header, the
 * NOTICE_STATE event and the CRC-32 both sides use to check the notice audio.
 */
#ifndef OHACP_MSG_NOTICE_H
#define OHACP_MSG_NOTICE_H

#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_wire.h"

#define OHACP_NOTICE_CAP_LEN      3u
#define OHACP_NOTICE_LANG_MAX     35u
#define OHACP_NOTICE_STATE_MIN    9u  /* without the language tag */
#define OHACP_NOTICE_WRITE_HDR    13u /* without the language tag */
#define OHACP_NOTICE_EVT_LEN      5u
#define OHACP_NOTICE_RATE_HZ      8000u
#define OHACP_NOTICE_FRAME_MS     20u
#define OHACP_NOTICE_FRAME_SPF    160u
#define OHACP_NOTICE_FRAME_BYTES  84u /* IMA ADPCM frame (spec 4.3): 4-byte header + 80 bytes */

typedef struct {
    uint8_t flags;   /* OHACP_NOTICECAP_* */
    uint16_t max_ms; /* longest notice */
} ohacp_notice_cap_t;

typedef struct {
    uint8_t enabled;
    uint8_t flags;      /* OHACP_NOTICEFLAG_* */
    uint16_t clip_ms;   /* 0 = no notice audio */
    uint32_t clip_crc;
    uint8_t lang_len;
    uint8_t lang[OHACP_NOTICE_LANG_MAX];
} ohacp_notice_state_t;

typedef struct {
    uint32_t offset, total, crc;
    uint8_t lang_len;
    const uint8_t *lang;  /* points into the body */
    const uint8_t *data;  /* points into the body */
    size_t data_len;
} ohacp_notice_write_t;

typedef struct {
    uint32_t recording_id;
    uint8_t result; /* OHACP_NOTICE_* */
} ohacp_notice_evt_t;

/* CRC-32 (IEEE 802.3, reflected, as zlib crc32): crc = ohacp_crc32(0, data, n) for one block,
 * or chain blocks by passing the previous result. */
uint32_t ohacp_crc32(uint32_t crc, const uint8_t *data, size_t n);

/* Bytes of notice audio for max_ms (whole frames). */
uint32_t ohacp_notice_max_bytes(uint16_t max_ms);
/* Duration of total bytes of notice audio, or 0 if total is not a whole number of frames. */
uint16_t ohacp_notice_ms(uint32_t total);

/* Longer bodies are accepted (later versions may append fields). */
int ohacp_notice_state_read(const uint8_t *body, size_t len, ohacp_notice_state_t *out);
void ohacp_notice_state_write(ohacp_wr_t *w, const ohacp_notice_state_t *in);
int ohacp_notice_write_read(const uint8_t *body, size_t len, ohacp_notice_write_t *out);
void ohacp_notice_write_write(ohacp_wr_t *w, const ohacp_notice_write_t *in);
int ohacp_notice_evt_read(const uint8_t *body, size_t len, ohacp_notice_evt_t *out);
void ohacp_notice_evt_write(ohacp_wr_t *w, const ohacp_notice_evt_t *in);

#endif /* OHACP_MSG_NOTICE_H */
