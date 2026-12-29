/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp/ohacp_msg_recording.h"

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

static const uint32_t rate_hz[] = {8000u, 12000u, 16000u, 24000u, 32000u, 48000u};
static const uint32_t duration_us[] = {7500u, 10000u, 20000u, 40000u, 60000u};

uint32_t ohacp_rate_hz(uint8_t rate_code)
{
    return rate_code < sizeof rate_hz / sizeof rate_hz[0] ? rate_hz[rate_code] : 0u;
}

uint32_t ohacp_duration_us(uint8_t duration_code)
{
    return duration_code < sizeof duration_us / sizeof duration_us[0] ? duration_us[duration_code]
                                                                       : 0u;
}

uint16_t ohacp_samples_per_frame(uint8_t rate_code, uint8_t duration_code)
{
    uint32_t hz = ohacp_rate_hz(rate_code), us = ohacp_duration_us(duration_code);
    uint32_t prod = hz / 100u * (us / 10u); /* = hz * us / 1000; rates are multiples of 100 Hz */
    if (hz == 0u || us == 0u || prod % 1000u != 0u) {
        return 0u;
    }
    return (uint16_t)(prod / 1000u);
}

static void config_read(ohacp_rd_t *r, ohacp_stream_config_t *c)
{
    c->layout = ohacp_rd_u8(r);
    c->codec = ohacp_rd_u8(r);
    c->rate = ohacp_rd_u8(r);
    c->duration = ohacp_rd_u8(r);
    c->kbps = ohacp_rd_u8(r);
    (void)ohacp_rd_u8(r); /* reserved */
}

int ohacp_start_req_read(const uint8_t *body, size_t len, ohacp_start_req_t *out)
{
    ohacp_rd_t r;
    uint8_t i;
    ohacp_rd_init(&r, body, len);
    out->retention = ohacp_rd_u8(&r);
    out->flags = ohacp_rd_u8(&r);
    out->count = ohacp_rd_u8(&r);
    if (r.err || out->count == 0u || out->count > OHACP_PREFS_MAX) {
        return OHACP_E_MALFORMED;
    }
    for (i = 0; i < out->count; i++) {
        config_read(&r, &out->prefs[i]);
    }
    return r.err ? OHACP_E_MALFORMED : OHACP_OK;
}

static void prefs_write(ohacp_wr_t *w, uint8_t count, const ohacp_stream_config_t *prefs)
{
    uint8_t i;
    ohacp_wr_u8(w, count);
    for (i = 0; i < count && i < OHACP_PREFS_MAX; i++) {
        const ohacp_stream_config_t *c = &prefs[i];
        ohacp_wr_u8(w, c->layout);
        ohacp_wr_u8(w, c->codec);
        ohacp_wr_u8(w, c->rate);
        ohacp_wr_u8(w, c->duration);
        ohacp_wr_u8(w, c->kbps);
        ohacp_wr_u8(w, 0);
    }
}

void ohacp_start_req_write(ohacp_wr_t *w, const ohacp_start_req_t *in)
{
    ohacp_wr_u8(w, in->retention);
    ohacp_wr_u8(w, in->flags);
    prefs_write(w, in->count, in->prefs);
}

int ohacp_set_config_req_read(const uint8_t *body, size_t len, ohacp_set_config_req_t *out)
{
    ohacp_rd_t r;
    uint8_t i;
    ohacp_rd_init(&r, body, len);
    out->recording_id = ohacp_rd_u32(&r);
    out->count = ohacp_rd_u8(&r);
    if (r.err || out->count == 0u || out->count > OHACP_PREFS_MAX) {
        return OHACP_E_MALFORMED;
    }
    for (i = 0; i < out->count; i++) {
        config_read(&r, &out->prefs[i]);
    }
    return r.err ? OHACP_E_MALFORMED : OHACP_OK;
}

void ohacp_set_config_req_write(ohacp_wr_t *w, const ohacp_set_config_req_t *in)
{
    ohacp_wr_u32(w, in->recording_id);
    prefs_write(w, in->count, in->prefs);
}

int ohacp_segment_body_read(ohacp_rd_t *r, ohacp_segment_started_t *out)
{
    uint8_t i, j;
    out->segment = ohacp_rd_u16(r);
    out->reason = ohacp_rd_u8(r);
    out->layout = ohacp_rd_u8(r);
    out->track_count = ohacp_rd_u8(r);
    if (r->err || out->track_count == 0u || out->track_count > OHACP_TRACKS_MAX) {
        return OHACP_E_MALFORMED;
    }
    for (i = 0; i < out->track_count; i++) {
        ohacp_track_desc_t *t = &out->tracks[i];
        t->track = ohacp_rd_u8(r);
        t->source = ohacp_rd_u8(r);
        t->codec = ohacp_rd_u8(r);
        t->rate = ohacp_rd_u8(r);
        t->spf = ohacp_rd_u16(r);
        t->kbps = ohacp_rd_u8(r);
        t->frame_bytes = ohacp_rd_u16(r);
        t->flags = ohacp_rd_u8(r);
        t->first_seq = ohacp_rd_u32(r);
        t->anchor_us = ohacp_rd_u64(r);
        if (t->track >= OHACP_TRACKS_MAX || t->spf == 0u) {
            return OHACP_E_MALFORMED;
        }
        for (j = 0; j < i; j++) {
            if (out->tracks[j].track == t->track) {
                return OHACP_E_MALFORMED;
            }
        }
    }
    return r->err ? OHACP_E_MALFORMED : OHACP_OK;
}

int ohacp_segment_started_read(const uint8_t *body, size_t len, ohacp_segment_started_t *out)
{
    ohacp_rd_t r;
    ohacp_rd_init(&r, body, len);
    out->recording_id = ohacp_rd_u32(&r);
    return ohacp_segment_body_read(&r, out);
}

void ohacp_segment_body_write(ohacp_wr_t *w, const ohacp_segment_started_t *in)
{
    uint8_t i;
    ohacp_wr_u16(w, in->segment);
    ohacp_wr_u8(w, in->reason);
    ohacp_wr_u8(w, in->layout);
    ohacp_wr_u8(w, in->track_count);
    for (i = 0; i < in->track_count && i < OHACP_TRACKS_MAX; i++) {
        const ohacp_track_desc_t *t = &in->tracks[i];
        ohacp_wr_u8(w, t->track);
        ohacp_wr_u8(w, t->source);
        ohacp_wr_u8(w, t->codec);
        ohacp_wr_u8(w, t->rate);
        ohacp_wr_u16(w, t->spf);
        ohacp_wr_u8(w, t->kbps);
        ohacp_wr_u16(w, t->frame_bytes);
        ohacp_wr_u8(w, t->flags);
        ohacp_wr_u32(w, t->first_seq);
        ohacp_wr_u64(w, t->anchor_us);
    }
}

void ohacp_segment_started_write(ohacp_wr_t *w, const ohacp_segment_started_t *in)
{
    ohacp_wr_u32(w, in->recording_id);
    ohacp_segment_body_write(w, in);
}

int ohacp_segment_track_index(const ohacp_segment_started_t *s, uint8_t track)
{
    uint8_t i;
    for (i = 0; i < s->track_count && i < OHACP_TRACKS_MAX; i++) {
        if (s->tracks[i].track == track) {
            return (int)i;
        }
    }
    return -1;
}

int ohacp_segment_ended_read(const uint8_t *body, size_t len, ohacp_segment_ended_t *out)
{
    ohacp_rd_t r;
    uint8_t i;
    ohacp_rd_init(&r, body, len);
    out->recording_id = ohacp_rd_u32(&r);
    out->segment = ohacp_rd_u16(&r);
    out->reason = ohacp_rd_u8(&r);
    out->track_count = ohacp_rd_u8(&r);
    if (r.err || out->track_count > OHACP_TRACKS_MAX) {
        return OHACP_E_MALFORMED;
    }
    for (i = 0; i < out->track_count; i++) {
        out->track[i] = ohacp_rd_u8(&r);
        out->end_seq[i] = ohacp_rd_u32(&r);
        if (out->track[i] >= OHACP_TRACKS_MAX) {
            return OHACP_E_MALFORMED;
        }
    }
    return r.err ? OHACP_E_MALFORMED : OHACP_OK;
}

void ohacp_segment_ended_write(ohacp_wr_t *w, const ohacp_segment_ended_t *in)
{
    uint8_t i;
    ohacp_wr_u32(w, in->recording_id);
    ohacp_wr_u16(w, in->segment);
    ohacp_wr_u8(w, in->reason);
    ohacp_wr_u8(w, in->track_count);
    for (i = 0; i < in->track_count && i < OHACP_TRACKS_MAX; i++) {
        ohacp_wr_u8(w, in->track[i]);
        ohacp_wr_u32(w, in->end_seq[i]);
    }
}

int ohacp_call_state_read(const uint8_t *body, size_t len, ohacp_call_state_t *out)
{
    if (len < 3u) {
        return OHACP_E_MALFORMED;
    }
    out->state = body[0];
    out->route = body[1];
    out->sco_codec = body[2];
    return OHACP_OK;
}

int ohacp_recording_state_read(const uint8_t *body, size_t len, ohacp_recording_state_t *out)
{
    if (len < 7u) {
        return OHACP_E_MALFORMED;
    }
    out->recording_id = ohacp_get_u32(body);
    out->state = body[4];
    out->retention = body[5];
    out->reason = body[6];
    return OHACP_OK;
}

int ohacp_buffer_state_read(const uint8_t *body, size_t len, ohacp_buffer_state_t *out)
{
    if (len < 6u) {
        return OHACP_E_MALFORMED;
    }
    out->level = body[0];
    out->pending_bytes = ohacp_get_u32(body + 1);
    out->flags = body[5];
    return OHACP_OK;
}

void ohacp_call_state_write(ohacp_wr_t *w, const ohacp_call_state_t *in)
{
    ohacp_wr_u8(w, in->state);
    ohacp_wr_u8(w, in->route);
    ohacp_wr_u8(w, in->sco_codec);
}

void ohacp_recording_state_write(ohacp_wr_t *w, const ohacp_recording_state_t *in)
{
    ohacp_wr_u32(w, in->recording_id);
    ohacp_wr_u8(w, in->state);
    ohacp_wr_u8(w, in->retention);
    ohacp_wr_u8(w, in->reason);
}

void ohacp_buffer_state_write(ohacp_wr_t *w, const ohacp_buffer_state_t *in)
{
    ohacp_wr_u8(w, in->level);
    ohacp_wr_u32(w, in->pending_bytes);
    ohacp_wr_u8(w, in->flags);
}
