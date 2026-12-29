/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Live sender (spec 4.5-4.9, 2.6): builds channel-1 messages from the audio queue for the
 * controller, packing up to 100 ms of frames per message, encrypting frames, reporting gaps,
 * sending POSITION / TIME_ANCHOR metadata and the segment events at boundaries. Messages are
 * built with the lock held, which only covers copying; live_msg belongs to the BLE task, so the
 * frames in it are encrypted after the lock is released.
 */
#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_audio.h"
#include "ohacp/ohacp_auth.h"
#include "ohacp/ohacp_budget.h"
#include "ohacp/ohacp_registry.h"

#define JUMP_LIMIT 32768u

static uint16_t now16(const ohacp_dev_t *d)
{
    return (uint16_t)ohacp_dev_now(d);
}

static int is_variable(uint8_t codec)
{
    return codec == OHACP_CODEC_OPUS || codec == OHACP_CODEC_SPEEX;
}

static size_t begin(ohacp_dev_t *d, ohacp_wr_t *w)
{
    ohacp_wr_init(w, d->rec.live_msg, sizeof d->rec.live_msg);
    return 0;
}

static size_t position(ohacp_dev_t *d, uint8_t t, uint32_t seq)
{
    ohacp_dev_track_t *k = &d->rec.tracks[t];
    ohacp_position_t pos;
    ohacp_wr_t w;
    (void)begin(d, &w);
    pos.recording_id = d->rec.id;
    pos.segment = d->rec.send.number;
    pos.seq = seq;
    ohacp_audio_write_position(&w, t, &pos);
    k->need_position = 0;
    k->last_msg_seq = seq;
    k->msg_sent = 1;
    return w.pos;
}

/* POSITION is due before a message at seq (spec 4.5). */
static int position_due(const ohacp_dev_track_t *k, uint32_t seq)
{
    return k->need_position || (k->msg_sent && seq - k->last_msg_seq >= JUMP_LIMIT);
}

static size_t gap_msg(ohacp_dev_t *d, uint8_t t, uint32_t count, uint8_t reason)
{
    ohacp_dev_track_t *k = &d->rec.tracks[t];
    ohacp_wr_t w;
    (void)begin(d, &w);
    ohacp_audio_write_live_hdr(&w, OHACP_KIND_GAP, t, reason, (uint16_t)k->send_seq);
    ohacp_wr_u16(&w, (uint16_t)count);
    k->last_msg_seq = k->send_seq;
    k->msg_sent = 1;
    k->send_seq += count;
    return w.pos;
}

/* Spool record of a referenced (SPOOL) frame record q at seq; 0 if it is gone (released after
 * a catch-up delivered it, or deleted): the frame is then skipped. */
static int ref_rec(const ohacp_dev_t *d, const ohacp_qrec_t *q, uint32_t seq, ohacp_srec_t *out)
{
    uint8_t b[4];
    if (!OHACP_DEV_SPOOL) {
        return 0; /* no references without a retention store */
    }
    ohacp_ring_get(&d->rec.ring, (uint16_t)(q->off + OHACP_QREC_HDR), b, 4);
    return ohacp_spool_read(&d->rec.spool, ohacp_get_u32(b), out) > 0u &&
           out->type == OHACP_SREC_FRAME && out->track == q->track && out->seq == seq;
}

/* Packs consecutive frames of track t starting at record f. Returns 0 if not ready yet; sets
 * *skipped if the first frame is no longer retained (it was skipped instead). */
static size_t frames_msg(ohacp_dev_t *d, uint8_t t, const ohacp_qrec_t *f, int *skipped)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_dev_track_t *k = &r->tracks[t];
    const ohacp_stream_config_t *c = &r->send.cfg;
    ohacp_dev_session_t *s = ohacp_dev_session_by_id(d, r->controller);
    ohacp_cost_t cost;
    ohacp_qrec_t q, list[OHACP_FRAMES_MAX];
    ohacp_srec_t sp[OHACP_FRAMES_MAX];
    uint16_t off = f->off, n, size = OHACP_LIVE_HDR_LEN, flen;
#if OHACP_CFG_TWS
    uint8_t flush = d->tws.flush; /* a role switch is coming: nothing waits to be packed */
#else
    uint8_t flush = 0;
#endif
    uint8_t count = 0, fpm, var = (uint8_t)is_variable(c->codec), i;
    uint32_t dur_ms = ohacp_duration_us(c->duration) / 1000u;
    ohacp_wr_t w;
    if (s == NULL || ohacp_stream_cost(c, d->att_mtu, &cost) != 0) {
        return 0;
    }
    fpm = cost.frames_per_msg;
    while ((n = ohacp_dev_q_read(d, off, &q)) > 0u && count < fpm) {
        if (q.type == OHACP_QREC_BOUNDARY) {
            flush = 1;
            break;
        }
        if (q.type != OHACP_QREC_TOMB && q.track == t) {
            if (q.type != OHACP_QREC_FRAME) {
                flush = 1;
                break;
            }
            flen = q.len;
            if (q.reason == OHACP_QREF) {
                if (!ref_rec(d, &q, k->send_seq + count, &sp[count])) {
                    if (count == 0u) { /* gone: skip this frame and let the caller go on */
                        ohacp_dev_q_tomb(d, &q);
                        k->send_seq++;
                        *skipped = 1;
                        return 0;
                    }
                    flush = 1;
                    break;
                }
                flen = sp[count].len;
            }
            if ((uint32_t)size + var + flen > sizeof r->live_msg) {
                flush = 1;
                break;
            }
            size = (uint16_t)(size + var + flen);
            list[count++] = q;
        }
        off = (uint16_t)(off + n);
    }
    if (count == 0u || (count < fpm && !flush &&
                        (uint16_t)(now16(d) - list[0].t_ms) + dur_ms < OHACP_DEV_PACK_WINDOW_MS)) {
        return 0;
    }
    (void)begin(d, &w);
    ohacp_audio_write_live_hdr(&w, OHACP_KIND_FRAMES, t, (uint8_t)(count - 1u),
                               (uint16_t)k->send_seq);
    for (i = 0; i < count; i++) {
        uint8_t *dst;
        int ref = OHACP_DEV_SPOOL && list[i].reason == OHACP_QREF; /* LIVE-only: no store code */
        flen = ref ? sp[i].len : list[i].len;
        if (var) {
            ohacp_wr_u8(&w, (uint8_t)flen);
        }
        dst = r->live_msg + w.pos;
        if (ref) {
            ohacp_spool_payload(&r->spool, &sp[i], dst);
            ohacp_spool_set_aux(&r->spool, &sp[i], (uint8_t)(sp[i].aux | OHACP_SREC_SENT));
        } else {
            ohacp_ring_get(&r->ring, (uint16_t)(list[i].off + OHACP_QREC_HDR), dst, flen);
        }
        w.pos += flen;
        ohacp_dev_q_tomb(d, &list[i]);
    }
    k->last_msg_seq = k->send_seq;
    k->msg_sent = 1;
    k->send_seq += count;
    return w.pos;
}

/* Removes the first head gap (or chunk of it). */
static void headgap_consume(ohacp_dev_track_t *k, uint32_t chunk)
{
    ohacp_dev_gap_t *g = &k->gaps[0];
    uint8_t i;
    g->seq += chunk;
    g->count -= chunk;
    if (g->count == 0u) {
        for (i = 1; i < k->ngaps; i++) {
            k->gaps[i - 1u] = k->gaps[i];
        }
        k->ngaps--;
    }
}

#define SKIPPED ((size_t)-1)

/* One step for track t: a message length, 0 if nothing is ready, or SKIPPED when a range
 * retained for catch-up was skipped (only the send position moved). */
static size_t step_track(ohacp_dev_t *d, uint8_t t)
{
    ohacp_dev_track_t *k = &d->rec.tracks[t];
    ohacp_qrec_t q;
    uint16_t off, n;
    size_t len;
    int skipped;
    if (k->ngaps > 0u) {
        ohacp_dev_gap_t *g = &k->gaps[0];
        uint32_t chunk = g->count > 0xFFFFu ? 0xFFFFu : g->count;
        if (g->reason == OHACP_DEV_GAP_SKIP) {
            k->send_seq += g->count;
            headgap_consume(k, g->count);
            return SKIPPED;
        }
        if (position_due(k, k->send_seq)) {
            return position(d, t, k->send_seq);
        }
        len = gap_msg(d, t, chunk, g->reason);
        headgap_consume(k, chunk);
        return len;
    }
    off = 0;
    while ((n = ohacp_dev_q_read(d, off, &q)) > 0u && q.type != OHACP_QREC_BOUNDARY) {
        if (q.type != OHACP_QREC_TOMB && q.track == t) {
            if (q.type == OHACP_QREC_GAP && q.reason == OHACP_DEV_GAP_SKIP) {
                k->send_seq += q.len;
                ohacp_dev_q_tomb(d, &q);
                return SKIPPED;
            }
            if (position_due(k, k->send_seq)) {
                return position(d, t, k->send_seq);
            }
            if (q.type == OHACP_QREC_GAP) {
                len = gap_msg(d, t, q.len, q.reason);
                ohacp_dev_q_tomb(d, &q);
            } else if (q.type == OHACP_QREC_ANCHOR) {
                uint8_t a[8];
                ohacp_wr_t w;
                ohacp_ring_get(&d->rec.ring, (uint16_t)(q.off + OHACP_QREC_HDR), a, 8);
                (void)begin(d, &w);
                ohacp_audio_write_live_hdr(&w, OHACP_KIND_META, t, OHACP_META_TIME_ANCHOR,
                                           (uint16_t)k->send_seq);
                ohacp_wr_bytes(&w, a, 8);
                len = w.pos;
                ohacp_dev_q_tomb(d, &q);
            } else {
                skipped = 0;
                len = frames_msg(d, t, &q, &skipped);
                if (skipped) {
                    return SKIPPED;
                }
            }
            return len;
        }
        off = (uint16_t)(off + n);
    }
    return 0;
}

/* Next message for track t, or 0 if it has nothing ready. */
static size_t build_track(ohacp_dev_t *d, uint8_t t)
{
    size_t len;
    while ((len = step_track(d, t)) == SKIPPED) {
    }
    return len;
}

/* Next live message, or 0. A boundary is handled on its own call: its events go out on the
 * control channel before any audio of the next segment is built. */
static size_t build(ohacp_dev_t *d)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_qrec_t q;
    size_t len;
    uint8_t i, n, t;
    ohacp_dev_q_pop_tombs(d);
    n = r->send_valid ? ohacp_dev_layout_tracks(r->send.cfg.layout) : 0u;
    for (i = 0; i < n; i++) {
        t = (uint8_t)((unsigned)(r->rr + i) % n); /* unsigned: no signed division routine */
        if ((len = build_track(d, t)) > 0u) {
            r->rr = (uint8_t)(t + 1u);
            ohacp_dev_q_pop_tombs(d);
            return len;
        }
    }
    if (ohacp_dev_q_read(d, 0, &q) > 0u && q.type == OHACP_QREC_BOUNDARY) {
        (void)ohacp_dev_live_boundary(d, &q);
    }
    return 0;
}

void ohacp_dev_crypt_frames(ohacp_dev_t *d, const ohacp_dev_session_t *s, uint32_t id, uint8_t t,
                            uint32_t seq, int var, size_t pos, size_t len)
{
    uint8_t *m = d->rec.live_msg, count = (uint8_t)((m[0] & 0x0Fu) + 1u);
    size_t flen = var ? 0u : (len - pos) / count;
    while (count-- > 0u) {
        if (var) {
            flen = m[pos++];
        }
        ohacp_audio_crypt(&s->sk, id, t, seq++, m + pos, flen);
        pos += flen;
    }
}

/* Builds the next live message and encrypts it if it carries frames. */
static size_t next_msg(ohacp_dev_t *d)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_dev_session_t *s;
    size_t len;
    uint8_t t = 0;
    int frames;
    ohacp_dev_lock(d);
    len = build(d);
    ohacp_dev_unlock(d);
    frames = len > 0u && (r->live_msg[0] >> 6) == OHACP_KIND_FRAMES;
    if (frames) {
        t = (uint8_t)((r->live_msg[0] >> 4) & 3u);
    }
    s = frames ? ohacp_dev_session_by_id(d, r->controller) : NULL; /* found by frames_msg */
    if (s != NULL) {
        ohacp_dev_crypt_frames(d, s, r->id, t, r->tracks[t].last_msg_seq,
                               is_variable(r->send.cfg.codec), OHACP_LIVE_HDR_LEN, len);
    }
    return len;
}

size_t ohacp_dev_live_next(ohacp_dev_t *d, uint8_t *out, size_t out_cap, uint8_t lseq)
{
    ohacp_dev_rec_t *r = &d->rec;
    size_t n = 0, len;
    if (!r->live_active && !r->bulk_active && r->controller != 0u && (len = next_msg(d)) > 0u) {
        ohacp_frag_init(&r->live_frag, OHACP_CH_LIVE, r->live_msg, len);
        r->live_active = 1;
    }
    if (r->live_active) {
        n = ohacp_frag_next(&r->live_frag, lseq, out, out_cap);
        if (r->live_frag.done) {
            r->live_active = 0;
        }
    }
    return n;
}
