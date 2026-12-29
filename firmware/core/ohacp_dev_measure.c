/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * ANC_MEASURE (spec 3.13, ADR-0014, development firmware only): records both ANC microphones on
 * flash while the earphone plays a sweep or an external loudspeaker plays noise.
 *
 * The low-latency path only copies two samples into a small queue of 10 ms frames and computes the
 * sweep; ohacp_dev_poll() moves the frames into the normal recording path. A frame that finds the
 * queue full is lost as a whole and reported as a gap; the sweep goes on, so later frames stay
 * aligned with it. The path and the BLE task run on the same core or see each other's volatile
 * writes in order.
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_budget.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

#if OHACP_DEV_ANC_MEASURE

#define STALL_MS 1000u /* the low-latency path is not running */

static ohacp_dev_mframe_t *slot(ohacp_dev_t *d, uint8_t i)
{
    return &d->debug.q[i % OHACP_CFG_ANC_MEASURE_FRAMES];
}

/* ---- low-latency path ---- */

int16_t ohacp_dev_measure_sample(ohacp_dev_t *d, int16_t ref, int16_t err, int16_t music)
{
    ohacp_dev_debug_t *m = &d->debug;
    int16_t out = 0;
    if (!m->started) {
        if (!m->keep && d->noise.anc.gain_q15 != 0) {
            return ohacp_anc_process(&d->noise.anc, ref, err, music); /* still fading out */
        }
        m->started = 1;
    }
    if (m->keep) {
        out = ohacp_anc_process(&d->noise.anc, ref, err, music);
    } else if (m->sound_left > 0u) {
        m->sound_left--;
        out = ohacp_sweep_next(&m->sweep);
    }
    if (m->k == 0u) {
        m->skip = (uint8_t)(m->wr - m->rd) == OHACP_CFG_ANC_MEASURE_FRAMES;
        if (m->skip) {
            m->lost++;
        } else {
            slot(d, m->wr)->lost = m->lost;
            m->lost = 0;
        }
    }
    if (!m->skip) {
        ohacp_dev_mframe_t *f = slot(d, m->wr);
        f->mic[0][m->k] = ref;
        f->mic[1][m->k] = err;
    }
    if (++m->k == m->spf) {
        m->k = 0;
        if (!m->skip) {
            m->wr = (uint8_t)(m->wr + 1u);
        }
        if (--m->frames_left == 0u) {
            m->run = 0;
        }
    }
    return out;
}

/* ---- BLE task ---- */

/* The configuration of a measurement; 0 if this device cannot make one. */
static int config(const ohacp_dev_t *d, ohacp_stream_config_t *c)
{
    const ohacp_caps_t *caps = d->cfg.caps;
    uint32_t hz = d->noise.anc.rate_hz;
    uint8_t i;
    memset(c, 0, sizeof *c);
    c->layout = OHACP_LAYOUT_ANC_MEASURE;
    c->codec = OHACP_CODEC_PCM;
    c->duration = OHACP_DUR_10MS;
    while (ohacp_rate_hz(c->rate) != hz) {
        if (++c->rate > OHACP_RATE_48000) {
            return 0;
        }
    }
    if (!ohacp_dev_archive_ready(d) || (d->cfg.features & OHACP_FEAT_OFFLINE) == 0u ||
        ohacp_frame_bytes(c) > OHACP_CFG_ENC_FRAME_MAX) {
        return 0;
    }
    for (i = 0; i < caps->ncodecs; i++) { /* clients learn the sample rate from it */
        const ohacp_codec_cap_t *k = &caps->codecs[i];
        if (k->codec == OHACP_CODEC_PCM && k->layouts == (1u << OHACP_LAYOUT_ANC_MEASURE) &&
            k->rates == (uint8_t)(1u << c->rate)) {
            return 1;
        }
    }
    return 0;
}

int ohacp_dev_measure_available(const ohacp_dev_t *d)
{
    ohacp_stream_config_t c;
    return config(d, &c);
}

int ohacp_dev_rec_audience(const ohacp_dev_t *d)
{
    uint8_t i;
    if (!d->debug.on) {
        return 0;
    }
    for (i = 0; i < OHACP_CFG_MAX_SESSIONS; i++) {
        if (d->sessions[i].active && d->sessions[i].slot == d->debug.binding) {
            return d->sessions[i].id;
        }
    }
    return -1;
}

/* Free flash for so many frames of both tracks, besides the sector with the descriptions. */
static int fits(const ohacp_dev_t *d, uint32_t frames, uint16_t frame_bytes)
{
    const ohacp_archive_geom_t *g = &d->rec.arc.geom;
    uint32_t unit = g->prog_unit, rec = (OHACP_ARCH_REC_HDR + frame_bytes + unit - 1u) / unit * unit;
    uint32_t per_sector = (g->sector_size - OHACP_ARCH_SECTOR_HDR) / rec;
    return per_sector > 0u &&
           (2u * frames + per_sector - 1u) / per_sector + 1u <= ohacp_archive_free_bytes(&d->rec.arc) / g->sector_size;
}

static void take(ohacp_dev_t *d, uint32_t lost)
{
    if (lost > 0u) {
        ohacp_dev_capture_lost(d, OHACP_SOURCE_REF_MIC, lost, OHACP_GAP_OVERFLOW);
        ohacp_dev_capture_lost(d, OHACP_SOURCE_ERR_MIC, lost, OHACP_GAP_OVERFLOW);
    }
}

/* Moves the waiting frames into the recording; 1 if there were any. */
static int drain(ohacp_dev_t *d)
{
    ohacp_dev_debug_t *m = &d->debug;
    int any = m->rd != m->wr;
    while (m->rd != m->wr) {
        const ohacp_dev_mframe_t *f = slot(d, m->rd);
        take(d, f->lost);
        ohacp_dev_capture_pcm(d, OHACP_SOURCE_REF_MIC, f->mic[0], m->spf, OHACP_TIME_UNKNOWN);
        ohacp_dev_capture_pcm(d, OHACP_SOURCE_ERR_MIC, f->mic[1], m->spf, OHACP_TIME_UNKNOWN);
        m->rd = (uint8_t)(m->rd + 1u);
    }
    return any;
}

/* The path goes back to noise cancellation, unless its protection had stopped it. */
static void restore(ohacp_dev_t *d)
{
    d->debug.run = 0;
    d->debug.on = 0;
    if (!d->debug.keep && (d->noise.st.flags & OHACP_NOISEFLAG_ANC_STOPPED) == 0u) {
        ohacp_dev_anc_apply(d);
    }
}

void ohacp_dev_measure_stop(ohacp_dev_t *d, uint8_t end_reason, uint8_t state_reason, const ohacp_req_t *q)
{
    ohacp_dev_debug_t *m = &d->debug;
    if (!m->on) {
        return;
    }
    m->run = 0;
    (void)drain(d);
    take(d, m->lost);
    ohacp_dev_rec_finish(d, end_reason, state_reason, q);
    restore(d);
}

void ohacp_dev_measure_poll(ohacp_dev_t *d, uint32_t now)
{
    ohacp_dev_debug_t *m = &d->debug;
    uint8_t running = m->run; /* before the queue: nothing is added once it is clear */
    if (!m->on) {
        return;
    }
    if (d->rec.id != m->id || d->rec.state != OHACP_RECSTATE_CAPTURING) {
        restore(d); /* the recording was ended for another reason: its binding is gone */
        return;
    }
    if (drain(d)) {
        m->seen_ms = now;
    }
    if (!running) {
        ohacp_dev_measure_stop(d, OHACP_SEGEND_RECORDING_STOP, OHACP_RECREASON_DEVICE_LOCAL, NULL);
    } else if ((uint32_t)(now - m->seen_ms) >= STALL_MS) {
        ohacp_dev_measure_stop(d, OHACP_SEGEND_CAPTURE_LOST, OHACP_RECREASON_ERROR, NULL);
    }
}

static void begin(ohacp_dev_t *d, const ohacp_anc_measure_t *a, uint32_t samples, uint32_t frames, uint16_t spf)
{
    ohacp_dev_debug_t *m = &d->debug;
    ohacp_sweep_params_t p;
    m->keep = (a->flags & OHACP_MEASUREFLAG_KEEP_LISTENING) != 0u;
    m->seen_ms = ohacp_dev_now(d);
    m->rd = m->wr = 0;
    m->started = m->skip = 0;
    m->spf = spf;
    m->k = 0;
    m->frames_left = frames;
    m->sound_left = 0;
    m->lost = 0;
    if (a->stimulus == OHACP_STIMULUS_SWEEP) {
        p.start_hz = a->start_hz;
        p.amplitude = a->amplitude;
        p.growth = a->growth;
        p.duration_ms = a->duration_ms;
        p.pause_ms = a->pause_ms;
        ohacp_sweep_init(&m->sweep, &p, d->noise.anc.rate_hz);
        m->sound_left = samples;
    }
    if (!m->keep) {
        ohacp_anc_select(&d->noise.anc, NULL);
    }
    m->run = 1; /* the path may take over from here */
}

void ohacp_dev_anc_measure(ohacp_dev_t *d, const ohacp_req_t *q, const ohacp_dev_session_t *s)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_start_req_t req;
    ohacp_anc_measure_t a;
    uint32_t samples, frames;
    uint16_t spf;
    uint8_t body[4];
    int st;
    memset(&req, 0, sizeof req);
    if (!config(d, &req.prefs[0])) {
        ohacp_dev_respond(d, q, OHACP_ST_UNSUPPORTED, NULL, 0);
        return;
    }
    if ((s->permissions & (OHACP_PERM_RECORD | OHACP_PERM_STORAGE)) != (OHACP_PERM_RECORD | OHACP_PERM_STORAGE)) {
        ohacp_dev_respond(d, q, OHACP_ST_NOT_PERMITTED, NULL, 0);
        return;
    }
    if (!ohacp_dev_check_body(d, q, OHACP_ANC_MEASURE_LEN, NULL, 0)) {
        return;
    }
    if (ohacp_anc_measure_read(q->body, q->body_len, &a) != OHACP_OK ||
        !ohacp_anc_measure_ok(&a, d->noise.anc.rate_hz) || a.amplitude > OHACP_CFG_ANC_MEASURE_PEAK_MAX) {
        ohacp_dev_respond(d, q, OHACP_ST_INVALID_PARAM, NULL, 0);
        return;
    }
    if (d->call.state != OHACP_CALL_IDLE || r->state != OHACP_RECSTATE_STOPPED) {
        ohacp_dev_respond(d, q, OHACP_ST_BAD_STATE, NULL, 0);
        return;
    }
    if (r->controller != 0u && r->controller != s->id) {
        ohacp_dev_respond(d, q, OHACP_ST_CONTROLLED_BY_OTHER, NULL, 0);
        return;
    }
    if ((st = ohacp_dev_rec_admit(d, OHACP_RETAIN_ARCHIVE)) != OHACP_ST_OK) {
        ohacp_dev_respond(d, q, (uint8_t)st, NULL, 0);
        return;
    }
    spf = ohacp_samples_per_frame(req.prefs[0].rate, req.prefs[0].duration);
    samples = d->noise.anc.rate_hz / 100u * a.duration_ms / 10u + d->noise.anc.rate_hz / 100u * a.pause_ms / 10u;
    samples *= a.repeats;
    frames = (samples + spf - 1u) / spf;
    if (!fits(d, frames, ohacp_frame_bytes(&req.prefs[0]))) {
        ohacp_dev_respond(d, q, OHACP_ST_STORAGE_FULL, NULL, 0);
        return;
    }
    ohacp_dev_rec_session_gone(d, s->id, 1); /* no controller: nothing of this goes out live */
    req.retention = OHACP_RETAIN_ARCHIVE;
    req.count = 1;
    ohacp_dev_rec_begin(d, &req, 0, 1);
    ohacp_dev_store_set_access(ohacp_dev_store_cur(d), (uint8_t)(1u << s->slot));
    d->debug.on = 1;
    d->debug.id = r->id;
    d->debug.binding = s->slot;
    ohacp_put_u32(body, r->id);
    ohacp_dev_respond(d, q, OHACP_ST_OK, body, sizeof body);
    ohacp_dev_rec_state_event(d, OHACP_RECREASON_CLIENT);
    ohacp_dev_rec_first_segment(d, 0);
    begin(d, &a, samples, frames, spf);
}

#endif /* OHACP_DEV_ANC_MEASURE */
