/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * GET_CAPABILITIES response pages (spec 3.5). The reader merges pages into one ohacp_caps_t
 * (call ohacp_caps_init once, then ohacp_caps_read_page for every page); strings are copied and
 * truncated to OHACP_CAPS_STR_MAX. The writer emits one page body; the device splits TLVs
 * across pages itself. Settings and actions (spec 3.11, 3.12) have their own reader and writer, so
 * that firmware without them does not pay for them.
 */
#ifndef OHACP_MSG_CAPS_H
#define OHACP_MSG_CAPS_H

#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_msg_recording.h"
#include "ohacp/ohacp_msg_noise.h"
#include "ohacp/ohacp_msg_notice.h"
#include "ohacp/ohacp_msg_settings.h"
#include "ohacp/ohacp_wire.h"

#define OHACP_CODEC_CAPS_MAX  8u
#define OHACP_CAPS_STR_MAX    32u
#define OHACP_CODEC_CAP_LEN   7u
#define OHACP_BUFFER_CAP_LEN  12u
#define OHACP_LINK_BUDGET_LEN 4u
#define OHACP_TIER_NONE       0xFFu
#define OHACP_CAPS_SETTINGS_MAX 224u

typedef struct {
    uint8_t codec;
    uint8_t rates;      /* bit n = sample rate code n */
    uint8_t layouts;    /* bit n = track layout code n */
    uint8_t durations;  /* bit n = frame duration code n */
    uint8_t min_kbps;   /* per track; 0 for fixed-rate codecs */
    uint8_t max_kbps;
    uint8_t flags;      /* OHACP_CODEC_FLAG_* */
} ohacp_codec_cap_t;

typedef struct {
    char brand[OHACP_CAPS_STR_MAX + 1];  /* as written on the product; empty if absent */
    char model[OHACP_CAPS_STR_MAX + 1];  /* without the brand */
    char fw_version[OHACP_CAPS_STR_MAX + 1];
    char chip[OHACP_CAPS_STR_MAX + 1];
    uint8_t has_sdk_version;
    uint8_t sdk_major, sdk_minor;
    uint16_t sdk_patch;
    uint16_t vendor_id;            /* 0xFFFF if unknown or absent */
    uint8_t ncodecs;
    ohacp_codec_cap_t codecs[OHACP_CODEC_CAPS_MAX];
    uint8_t has_buffer;
    uint32_t ram_bytes, spool_bytes, archive_bytes;
    uint8_t has_link_budget;
    uint16_t call_kbps, idle_kbps; /* measured (ADR-0008); 0 = not measured */
    uint8_t bind_slots;
    uint8_t tier;                  /* OHACP_TIER_NONE if absent */
    uint8_t has_noise;             /* NOISE_CAP present (spec 3.10) */
    ohacp_noise_cap_t noise;
    uint8_t has_notice;            /* NOTICE_CAP present (spec 5.11) */
    ohacp_notice_cap_t notice;
    const uint8_t *settings;       /* what SETTING_CAP offers (spec 3.11): entries as in ohacp_msg_settings.h; a
                                      constant table on a device, the buffer of ohacp_caps_read_settings on a client */
    uint16_t settings_len;         /* 0: none */
    uint8_t actions;               /* ACTION_CAP (spec 3.12): bit n = OHACP_ACTION_* n + 1 */
    uint8_t find_parts;            /* OHACP_PART_* that FIND can make sound */
    uint8_t last_page;             /* page number of the last page read */
    uint8_t more;                  /* 1 if the device announced another page */
} ohacp_caps_t;

void ohacp_caps_init(ohacp_caps_t *c);

/*
 * Merges one response page. Returns OHACP_OK, OHACP_E_MALFORMED (truncated or short fixed-size
 * TLV) or OHACP_E_UNSUPPORTED (unknown critical TLV: the client must discard the message).
 * Codec entries beyond OHACP_CODEC_CAPS_MAX are ignored.
 */
int ohacp_caps_read_page(const uint8_t *body, size_t len, ohacp_caps_t *c);

/*
 * Adds the settings a page offers to buf, which holds *used bytes of earlier pages (0 before the first).
 * What this version does not know, makes no sense, is there already or does not fit is left out.
 * Returns OHACP_OK or OHACP_E_MALFORMED. OHACP_CAPS_SETTINGS_MAX bytes hold every setting of version 1.
 */
int ohacp_caps_read_settings(const uint8_t *body, size_t len, uint8_t *buf, size_t cap, uint16_t *used);

/* Writes a page holding every field of *c except settings (device side; small devices fit in one page). */
void ohacp_caps_write_page(ohacp_wr_t *w, uint8_t page, uint8_t more, const ohacp_caps_t *c);

/* Adds the settings and actions of *c to the page. */
void ohacp_caps_write_settings(ohacp_wr_t *w, const ohacp_caps_t *c);

/* Looks up the capability entry for a codec; NULL if absent. */
const ohacp_codec_cap_t *ohacp_caps_codec(const ohacp_caps_t *c, uint8_t codec);

/*
 * 1 if the device declared support for this configuration: codec, rate, layout and duration
 * bits, and kbps within [min_kbps, max_kbps] for variable-rate codecs.
 */
int ohacp_caps_supports(const ohacp_caps_t *c, const ohacp_stream_config_t *cfg);

#endif /* OHACP_MSG_CAPS_H */
