/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Capture side (spec 4.1): a read-only tap on the call path. Never waits: when the queue is
 * full the frame is counted as a gap (OVERFLOW). While no controller is attached LIVE frames are
 * only counted (the client later gets a LINK gap); SPOOL frames are still retained.
 */
#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_budget.h"
#include "ohacp/ohacp_registry.h"

/* Track carrying a source in the capture segment, or -1. */
static int track_of(const ohacp_dev_t *d, uint8_t source)
{
    const ohacp_dev_rec_t *r = &d->rec;
    uint8_t t, n;
    if (!r->capturing) {
        return -1;
    }
    n = ohacp_dev_layout_tracks(r->cap.cfg.layout);
    for (t = 0; t < n; t++) {
        if (ohacp_dev_track_source(r->cap.cfg.layout, t) == source) {
            return t;
        }
    }
    return -1;
}

static int pcm_codec(uint8_t codec)
{
    return OHACP_CFG_PCM_INPUT && (codec == OHACP_CODEC_IMA_ADPCM || codec == OHACP_CODEC_PCM);
}

void ohacp_dev_capture_need(ohacp_dev_t *d, uint8_t source, ohacp_capture_need_t *out)
{
    const ohacp_stream_config_t *c;
    int t;
    ohacp_dev_lock(d);
    t = track_of(d, source);
    out->mode = OHACP_CAPTURE_OFF;
    if (t >= 0) {
        c = &d->rec.cap.cfg;
        out->mode = pcm_codec(c->codec) ? OHACP_CAPTURE_PCM : OHACP_CAPTURE_FRAMES;
        out->codec = c->codec;
        out->rate_hz = ohacp_rate_hz(c->rate);
        out->spf = ohacp_samples_per_frame(c->rate, c->duration);
    }
    ohacp_dev_unlock(d);
}

/* Adds seq to the pending capture-side gap. With retention, mixed causes become SKIP (the
 * retention store knows each frame's fate; catch-up reports it), otherwise OVERFLOW. */
static void lose(ohacp_dev_track_t *k, uint32_t seq, uint8_t reason, int retained)
{
    if (k->ovf_count == 0u) {
        k->ovf_seq = seq;
        k->ovf_reason = reason;
    } else if (k->ovf_reason != reason) {
        k->ovf_reason = retained ? OHACP_DEV_GAP_SKIP : OHACP_GAP_OVERFLOW;
    }
    k->ovf_count++;
}

/* First frame of the capture segment: its time is the SEGMENT_STARTED anchor. */
static void first_anchor(ohacp_dev_t *d, uint8_t t, uint32_t seq, uint64_t t_us)
{
    ohacp_dev_rec_t *r = &d->rec;
    if (seq != r->cap.first_seq[t] || (r->cap.anchor_valid & (1u << t))) {
        return;
    }
    r->cap.anchor_valid |= (uint8_t)(1u << t);
    r->cap.anchor_us[t] = t_us;
    if (r->cap_tq != 0xFFu) {
        r->tq[r->cap_tq].start.anchor_valid |= (uint8_t)(1u << t);
        r->tq[r->cap_tq].start.anchor_us[t] = t_us;
    }
    ohacp_dev_store_anchor(d, t, t_us);
}

/* Queues one finished frame (or a lost one when frame == NULL). With SPOOL retention the frame
 * is stored first and the queue only references it; a frame the queue cannot take is then
 * skipped on the live channel instead of reported as lost. */
static void emit(ohacp_dev_t *d, uint8_t t, const uint8_t *frame, uint16_t len, uint64_t t_us,
                 uint8_t lost_reason)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_dev_track_t *k = &r->tracks[t];
    uint32_t seq = k->cap_seq++, ref = 0;
    uint8_t anchor[8];
    int kept = 0, first, ok;
    first = OHACP_CFG_CAPTURE_TIMESTAMPS && frame != NULL && t_us != OHACP_TIME_UNKNOWN &&
            seq == r->cap.first_seq[t] && !(r->cap.anchor_valid & (1u << t));
    if (first) {
        first_anchor(d, t, seq, t_us);
    }
    if (OHACP_DEV_SPOOL && r->rslot != OHACP_DEV_NO_SLOT) {
        kept = ohacp_dev_store_frame(d, t, seq, frame, len, lost_reason, &ref);
    }
    if (r->controller == 0u) {
        return; /* LIVE: counted only, reported later as a LINK gap; SPOOL: fetched later */
    }
    if (frame == NULL) {
        if (k->ovf_count > 0u && k->ovf_reason != lost_reason) {
            (void)ohacp_dev_flush_capture_gap(d, t); /* keep causes apart when there is room */
        }
        lose(k, seq, lost_reason, r->rslot != OHACP_DEV_NO_SLOT);
        return;
    }
    if (k->ovf_count > 0u && (!ohacp_dev_flush_capture_gap(d, t) || k->ovf_count > 0u)) {
        lose(k, seq, kept ? OHACP_DEV_GAP_SKIP : OHACP_GAP_OVERFLOW, kept);
        r->buf_overflow = (uint8_t)(r->buf_overflow | !kept);
        return;
    }
    if (OHACP_CFG_CAPTURE_TIMESTAMPS && t_us != OHACP_TIME_UNKNOWN && !first &&
        (uint32_t)(ohacp_dev_now(d) - k->anchor_ms) >= OHACP_DEV_ANCHOR_EVERY_MS) {
        ohacp_put_u32(anchor, (uint32_t)t_us);
        ohacp_put_u32(anchor + 4, (uint32_t)(t_us >> 32));
        if (ohacp_dev_q_put(d, OHACP_QREC_ANCHOR, t, 0, 8, anchor, 8)) {
            k->anchor_ms = ohacp_dev_now(d);
        }
    }
    if (kept) {
        uint8_t b[4];
        ohacp_put_u32(b, ref);
        ok = ohacp_dev_q_put(d, OHACP_QREC_FRAME, t, OHACP_QREF, 4, b, 4);
    } else {
        ok = ohacp_dev_q_put(d, OHACP_QREC_FRAME, t, 0, len, frame, len);
    }
    if (!ok) {
        lose(k, seq, kept ? OHACP_DEV_GAP_SKIP : OHACP_GAP_OVERFLOW, kept);
        r->buf_overflow = (uint8_t)(r->buf_overflow | !kept);
    }
}

#if OHACP_CFG_PCM_INPUT
/* Duration of i samples at hz in microseconds, without 64-bit division (rates are multiples of
 * 100 Hz). */
static uint32_t samples_us(uint32_t i, uint32_t hz)
{
    return i / hz * 1000000u + i % hz * 10000u / (hz / 100u);
}

void ohacp_dev_capture_pcm(ohacp_dev_t *d, uint8_t source, const int16_t *pcm, size_t n,
                           uint64_t t_us)
{
    ohacp_dev_rec_t *r;
    const ohacp_stream_config_t *c;
    ohacp_dev_track_t *k;
    uint32_t hz;
    uint16_t spf;
    size_t i;
    int t;
    ohacp_dev_lock(d);
    r = &d->rec;
    t = track_of(d, source);
    if (t < 0 || !pcm_codec(r->cap.cfg.codec)) {
        ohacp_dev_unlock(d);
        return;
    }
    c = &r->cap.cfg;
    k = &r->tracks[t];
    hz = ohacp_rate_hz(c->rate);
    spf = ohacp_samples_per_frame(c->rate, c->duration);
    for (i = 0; i < n; i++) {
        if (k->k == 0u) {
            k->frame_valid = r->controller != 0u || r->rslot != OHACP_DEV_NO_SLOT;
            k->frame_t_us = t_us == OHACP_TIME_UNKNOWN
                                ? OHACP_TIME_UNKNOWN
                                : t_us + samples_us((uint32_t)i, hz);
            if (k->frame_valid && c->codec == OHACP_CODEC_IMA_ADPCM) {
                ohacp_adpcm_frame_begin(&k->adpcm, k->stage);
            }
        }
        if (k->frame_valid) {
            if (c->codec == OHACP_CODEC_IMA_ADPCM) {
                ohacp_adpcm_put_sample(&k->adpcm, k->stage, k->k, pcm[i]);
            } else {
                ohacp_put_u16(k->stage + 2u * k->k, (uint16_t)pcm[i]);
            }
        }
        if (++k->k == spf) {
            k->k = 0;
            emit(d, (uint8_t)t, k->frame_valid ? k->stage : NULL, ohacp_frame_bytes(c),
                 k->frame_t_us, OHACP_GAP_LINK);
        }
    }
    ohacp_dev_unlock(d);
}

#else
void ohacp_dev_capture_pcm(ohacp_dev_t *d, uint8_t source, const int16_t *pcm, size_t n,
                           uint64_t t_us)
{
    (void)d, (void)source, (void)pcm, (void)n, (void)t_us; /* frames only (OHACP_CFG_PCM_INPUT) */
}
#endif

void ohacp_dev_capture_frame(ohacp_dev_t *d, uint8_t source, const uint8_t *frame, size_t len,
                             uint64_t t_us)
{
    ohacp_dev_rec_t *r;
    const ohacp_stream_config_t *c;
    uint16_t fixed;
    int t;
    ohacp_dev_lock(d);
    r = &d->rec;
    t = track_of(d, source);
    if (t < 0 || pcm_codec(r->cap.cfg.codec)) {
        ohacp_dev_unlock(d);
        return;
    }
    c = &r->cap.cfg;
    fixed = (c->codec == OHACP_CODEC_OPUS || c->codec == OHACP_CODEC_SPEEX) ? 0u
                                                                           : ohacp_frame_bytes(c);
    if (frame == NULL) {
        emit(d, (uint8_t)t, NULL, 0, t_us, OHACP_GAP_SOURCE_LOSS);
    } else if ((fixed != 0u && len != fixed) || len == 0u || len > OHACP_CFG_ENC_FRAME_MAX ||
               (fixed == 0u && len > 255u)) {
        emit(d, (uint8_t)t, NULL, 0, t_us, OHACP_GAP_CAPTURE_ERROR);
    } else {
        emit(d, (uint8_t)t, frame, (uint16_t)len, t_us, 0);
    }
    ohacp_dev_unlock(d);
}

void ohacp_dev_capture_lost(ohacp_dev_t *d, uint8_t source, uint32_t count, uint8_t reason)
{
    int t;
    ohacp_dev_lock(d);
    t = track_of(d, source);
    while (t >= 0 && count-- > 0u) {
        emit(d, (uint8_t)t, NULL, 0, OHACP_TIME_UNKNOWN, reason);
    }
    ohacp_dev_unlock(d);
}
