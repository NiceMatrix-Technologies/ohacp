/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Catch-up (spec 5.6 FETCH, FETCH_CANCEL, FETCH_DONE): sends retained frames of a recording on
 * channel 2, encrypted for the requesting session, with GAP for what the device no longer
 * stores (original reason, or NOT_RETAINED). Bulk messages only use link packets the control
 * and live channels leave free (spec 2.6) and share the live message buffer. The lock is held
 * only while frames are copied out of the RAM store: reading flash and encrypting happen without
 * it, so capture never waits for them.
 */
#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_audio.h"
#include "ohacp/ohacp_auth.h"
#include "ohacp/ohacp_budget.h"
#include "ohacp/ohacp_msg_storage.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

#if OHACP_CFG_LIVE_MSG_MAX < OHACP_CFG_ENC_FRAME_MAX + 7
#error "ohacp_config.h: OHACP_CFG_LIVE_MSG_MAX must hold a catch-up header and the largest frame"
#endif

#define MSG_CAP (sizeof d->rec.live_msg < OHACP_DEV_TX_MAX ? sizeof d->rec.live_msg : OHACP_DEV_TX_MAX)

static void done_event(ohacp_dev_t *d, uint8_t status)
{
    uint8_t body[2];
    body[0] = d->rec.fetch.handle;
    body[1] = status;
    ohacp_dev_event(d, OHACP_EV_FETCH_DONE, d->rec.fetch.session, body, sizeof body);
    d->rec.fetch.active = 0;
}

void ohacp_dev_fetch(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_dev_fetch_t *f = &r->fetch;
    ohacp_fetch_req_t req;
    ohacp_dev_srec_t *e;
    uint8_t t;
    if (ohacp_fetch_req_read(q->body, q->body_len, &req) != OHACP_OK) {
        ohacp_dev_respond(d, q, OHACP_ST_INVALID_PARAM, NULL, 0);
        return;
    }
    if (!ohacp_dev_check_body(d, q, OHACP_FETCH_REQ_LEN, NULL, 0)) {
        return;
    }
    if (!ohacp_dev_store_need_storage(d, q, s)) {
        return;
    }
    if ((e = ohacp_dev_store_find(d, req.recording_id, s)) == NULL) {
        ohacp_dev_respond(d, q, ohacp_dev_store_missing(d, req.recording_id, s), NULL, 0);
        return;
    }
    if (f->active) {
        ohacp_dev_respond(d, q, OHACP_ST_BUSY, NULL, 0); /* one transfer at a time */
        return;
    }
    ohacp_dev_lock(d);
    f->active = 1;
    f->finishing = 0;
    if (++r->next_handle == 0u) {
        r->next_handle = 1;
    }
    f->handle = r->next_handle;
    f->session = s->id;
    f->slot = (uint8_t)(e - r->srec);
    for (t = 0; t < OHACP_DEV_TRACKS; t++) {
        uint32_t end = e->end_seq[t]; /* frames not captured yet are not part of the fetch */
        f->next[t] = req.from;
        f->to[t] = ((unsigned)req.tracks >> t & 1u) == 0u ? req.from : req.to < end ? req.to : end;
        if (f->to[t] < f->next[t]) {
            f->to[t] = f->next[t];
        }
        f->cursor[t] = r->spool.base;
    }
#if OHACP_DEV_ARCHIVE
    ohacp_dev_fetch_arc_start(d, e);
#endif
    ohacp_dev_unlock(d);
    ohacp_dev_respond(d, q, OHACP_ST_OK, &f->handle, 1);
}

void ohacp_dev_fetch_cancel(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s)
{
    ohacp_dev_fetch_t *f = &d->rec.fetch;
    if (!ohacp_dev_check_body(d, q, 1, NULL, 0) || !ohacp_dev_store_need_storage(d, q, s)) {
        return;
    }
    if (!f->active || f->handle != q->body[0] || f->session != s->id) {
        ohacp_dev_respond(d, q, OHACP_ST_NOT_FOUND, NULL, 0);
        return;
    }
    ohacp_dev_respond(d, q, OHACP_ST_OK, NULL, 0);
    done_event(d, OHACP_ST_CANCELLED);
}

void ohacp_dev_fetch_abort(ohacp_dev_t *d, uint8_t slot, uint8_t status)
{
    if (d->rec.fetch.active && d->rec.fetch.slot == slot) {
        done_event(d, status);
    }
}

void ohacp_dev_fetch_session_gone(ohacp_dev_t *d, uint8_t session)
{
    if (d->rec.fetch.session == session) {
        d->rec.fetch.active = 0; /* nobody to tell */
    }
}

void ohacp_dev_fetch_reset(ohacp_dev_t *d)
{
    d->rec.fetch.active = 0;
    d->rec.bulk_active = 0;
    d->rec.live_active = 0;
}

/* Segment description covering seq on track t, or NULL (no longer kept). */
const ohacp_dev_sseg_t *ohacp_dev_fetch_seg_of(const ohacp_dev_srec_t *e, uint8_t t, uint32_t seq)
{
    uint8_t i;
    for (i = e->nsegs; i-- > 0u;) {
        const ohacp_dev_sseg_t *g = &e->segs[(e->seg_head + i) % OHACP_DEV_SSEG_N];
        if (g->seg.first_seq[t] <= seq && (!g->ended || seq < g->end_seq[t])) {
            return g;
        }
    }
    return NULL;
}

size_t ohacp_dev_fetch_gap(ohacp_dev_t *d, uint8_t t, uint8_t reason, uint32_t count)
{
    ohacp_dev_fetch_t *f = &d->rec.fetch;
    ohacp_wr_t w;
    if (count > 0xFFFFu) {
        count = 0xFFFFu;
    }
    ohacp_wr_init(&w, d->rec.live_msg, MSG_CAP);
    ohacp_audio_write_bulk_hdr(&w, OHACP_KIND_GAP, t, reason, f->handle, f->next[t]);
    ohacp_wr_u16(&w, (uint16_t)count);
    f->next[t] += count;
    return w.pos;
}

/* Packs stored frames of track t from first (seq == next) on, not yet encrypted. Lock held. */
static size_t frames_msg(ohacp_dev_t *d, uint8_t t, const ohacp_srec_t *first)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_dev_fetch_t *f = &r->fetch;
    const ohacp_dev_srec_t *e = &r->srec[f->slot];
    const ohacp_dev_sseg_t *g = ohacp_dev_fetch_seg_of(e, t, first->seq);
    ohacp_cost_t cost;
    ohacp_srec_t rec = *first;
    ohacp_wr_t w;
    uint32_t pos = first->pos, seg_end = g != NULL && g->ended ? g->end_seq[t] : 0xFFFFFFFFu;
    uint8_t fpm = 1, count = 0, var = (uint8_t)((first->aux & OHACP_SREC_VAR) != 0u);
    uint16_t n;
    if (g != NULL && ohacp_stream_cost(&g->seg.cfg, d->att_mtu, &cost) == 0) {
        fpm = cost.frames_per_msg;
    }
    ohacp_wr_init(&w, r->live_msg, MSG_CAP);
    ohacp_audio_write_bulk_hdr(&w, OHACP_KIND_FRAMES, t, 0, f->handle, first->seq);
    for (;;) {
        if (w.pos + var + rec.len > w.cap) {
            break;
        }
        if (var) {
            ohacp_wr_u8(&w, (uint8_t)rec.len);
        }
        ohacp_spool_payload(&r->spool, &rec, r->live_msg + w.pos);
        w.pos += rec.len;
        ohacp_spool_set_aux(&r->spool, &rec, (uint8_t)(rec.aux | OHACP_SREC_SENT));
        count++;
        if (count == fpm || rec.seq + 1u >= f->to[t] || rec.seq + 1u >= seg_end) {
            break;
        }
        do { /* next record of this track: must be the next frame, same size class */
            pos += ohacp_spool_read(&r->spool, pos, &rec);
        } while ((n = ohacp_spool_read(&r->spool, pos, &rec)) > 0u &&
                 (rec.slot != f->slot || rec.track != t));
        if (n == 0u || rec.type != OHACP_SREC_FRAME || rec.seq != first->seq + count ||
            ((rec.aux & OHACP_SREC_VAR) != 0u) != var || (!var && rec.len != first->len)) {
            break;
        }
    }
    r->live_msg[0] = ohacp_audio_hdr_byte(OHACP_KIND_FRAMES, t, (uint8_t)(count - 1u));
    f->next[t] += count;
    f->cursor[t] = pos;
    return w.pos;
}

static size_t track_msg(ohacp_dev_t *d, uint8_t t, const ohacp_dev_session_t *s)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_dev_fetch_t *f = &r->fetch;
    ohacp_srec_t rec;
    uint32_t pos = f->cursor[t], end;
    uint16_t n;
    size_t len;
    ohacp_dev_lock(d);
    if ((uint32_t)(pos - r->spool.base) > r->spool.ring.used) {
        pos = r->spool.base;
    }
    while ((n = ohacp_spool_read(&r->spool, pos, &rec)) > 0u) {
        if (rec.slot == f->slot && rec.track == t && rec.type != OHACP_SREC_TOMB &&
            rec.seq + (rec.type == OHACP_SREC_GAP ? rec.len : 1u) > f->next[t]) {
            break;
        }
        pos += n;
    }
    f->cursor[t] = pos;
    if (n > 0u && rec.seq <= f->next[t] && rec.type == OHACP_SREC_FRAME) {
        len = frames_msg(d, t, &rec);
        ohacp_dev_unlock(d);
        if (len > 0u) {
            ohacp_dev_crypt_frames(d, s, r->srec[f->slot].id, t, rec.seq,
                                   (rec.aux & OHACP_SREC_VAR) != 0u, OHACP_BULK_HDR_LEN, len);
        }
        return len;
    }
    ohacp_dev_unlock(d);
    if (n == 0u || rec.seq > f->next[t]) { /* released or never stored */
        end = n == 0u || rec.seq > f->to[t] ? f->to[t] : rec.seq;
#if OHACP_DEV_ARCHIVE
        if ((r->srec[f->slot].arc & OHACP_DEV_ARC_ON) != 0u) {
            return ohacp_dev_fetch_arc(d, t, s, end); /* on flash (or 0: still looking) */
        }
#endif
        return ohacp_dev_fetch_lost(d, t, OHACP_GAP_NOT_RETAINED, end);
    }
    end = rec.seq + rec.len; /* a gap */
    return ohacp_dev_fetch_gap(d, t, rec.aux, (end < f->to[t] ? end : f->to[t]) - f->next[t]);
}

/* Next catch-up message into live_msg, or 0. */
static size_t build(ohacp_dev_t *d)
{
    ohacp_dev_fetch_t *f = &d->rec.fetch;
    ohacp_dev_session_t *s = ohacp_dev_session_by_id(d, f->session);
    uint8_t t;
    if (s == NULL) {
        f->active = 0;
        return 0;
    }
    for (t = 0; t < OHACP_DEV_TRACKS; t++) {
        if (f->next[t] < f->to[t]) {
            return track_msg(d, t, s);
        }
    }
    f->finishing = 1;
    return 0;
}

size_t ohacp_dev_bulk_next(ohacp_dev_t *d, uint8_t *out, size_t out_cap, uint8_t lseq)
{
    ohacp_dev_rec_t *r = &d->rec;
    size_t n = 0, len;
    if (!r->bulk_active && !r->live_active && r->fetch.active) {
        if (!r->fetch.finishing && (len = build(d)) > 0u) {
            ohacp_frag_init(&r->bulk_frag, OHACP_CH_BULK, r->live_msg, len);
            r->bulk_active = 1;
        } else if (r->fetch.finishing) {
            done_event(d, OHACP_ST_OK); /* after the last fragment of the last message */
        }
    }
    if (r->bulk_active) {
        n = ohacp_frag_next(&r->bulk_frag, lseq, out, out_cap);
        if (r->bulk_frag.done) {
            r->bulk_active = 0;
        }
    }
    if (!r->fetch.active) {
        ohacp_dev_store_gc(d);
    }
    return n;
}
