/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Reading ARCHIVE recordings back from flash (ADR-0010): FETCH of frames no longer in the RAM
 * retention store, and GET_RECORDING_INFO segments older than the ones kept in RAM. Scans are
 * bounded per poll (OHACP_DEV_ARC_SCAN records); a FETCH that has not found its place yet sends
 * nothing this time and continues on the next poll. Runs in the BLE task without the lock: flash
 * may be slow, and capture must not wait for it.
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_audio.h"
#include "ohacp/ohacp_auth.h"
#include "ohacp/ohacp_budget.h"
#include "ohacp/ohacp_msg_storage.h"
#include "ohacp/ohacp_registry.h"

#if OHACP_DEV_ARCHIVE

#define OHACP_DEV_ARC_SCAN 64u
#define MSG_CAP (sizeof d->rec.live_msg < OHACP_DEV_TX_MAX ? sizeof d->rec.live_msg : OHACP_DEV_TX_MAX)

void ohacp_dev_fetch_arc_start(ohacp_dev_t *d, const ohacp_dev_srec_t *e)
{
    uint8_t t;
    for (t = 0; t < OHACP_DEV_TRACKS; t++) {
        ohacp_archive_cursor_t *c = &d->rec.fetch.fcur[t];
        if (e->arc_id == 0u || ohacp_archive_seek(&d->rec.arc, e->arc_id, c) != 0) {
            memset(c, 0, sizeof *c);
        }
    }
}

static uint32_t rec_end(const ohacp_arec_t *rec, const uint8_t *payload)
{
    return rec->seq + (rec->type == OHACP_AREC_GAP ? ohacp_get_u16(payload) : 1u);
}

/* Finds the first FRAME or GAP of track t ending after fetch.next[t], without consuming it.
 * Returns 1 found, 0 none stored (yet), -1 scan budget used up. */
static int peek(ohacp_dev_t *d, uint8_t t, ohacp_arec_t *rec, uint8_t *buf, unsigned *scan)
{
    ohacp_dev_fetch_t *f = &d->rec.fetch;
    for (;;) {
        ohacp_archive_cursor_t c = f->fcur[t];
        if (*scan == 0u) {
            return -1;
        }
        (*scan)--;
        if (ohacp_archive_next(&d->rec.arc, &c, rec, buf, OHACP_CFG_ENC_FRAME_MAX) <= 0) {
            return 0;
        }
        /* A frame larger than this firmware handles (written before an update) is left out: it
         * becomes a gap. */
        if (rec->track == t && ((rec->type == OHACP_AREC_FRAME &&
                                 rec->len <= OHACP_CFG_ENC_FRAME_MAX) ||
                                (rec->type == OHACP_AREC_GAP && rec->len == 2u)) &&
            rec_end(rec, buf) > f->next[t]) {
            return 1;
        }
        f->fcur[t] = c;
    }
}

/* Frames of track t from flash, starting at fetch.next[t] (stored there). */
static size_t frames(ohacp_dev_t *d, uint8_t t, const ohacp_dev_session_t *s,
                     const ohacp_arec_t *first, uint32_t end, unsigned *scan)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_dev_fetch_t *f = &r->fetch;
    const ohacp_dev_srec_t *e = &r->srec[f->slot];
    const ohacp_dev_sseg_t *g;
    uint8_t buf[OHACP_CFG_ENC_FRAME_MAX], fpm = 1, count = 0;
    uint8_t var = (uint8_t)((first->aux & OHACP_SREC_VAR) != 0u);
    uint32_t seg_end = 0xFFFFFFFFu;
    ohacp_cost_t cost;
    ohacp_arec_t rec;
    ohacp_wr_t w;
    ohacp_dev_lock(d); /* capture may be adding to this recording */
    g = ohacp_dev_fetch_seg_of(e, t, first->seq);
    if (g != NULL && ohacp_stream_cost(&g->seg.cfg, d->att_mtu, &cost) == 0) {
        fpm = cost.frames_per_msg;
    }
    if (g != NULL && g->ended) {
        seg_end = g->end_seq[t];
    }
    ohacp_dev_unlock(d);
    ohacp_wr_init(&w, r->live_msg, MSG_CAP);
    ohacp_audio_write_bulk_hdr(&w, OHACP_KIND_FRAMES, t, 0, f->handle, first->seq);
    while (count < fpm && f->next[t] < end && f->next[t] < seg_end &&
           peek(d, t, &rec, buf, scan) == 1 && rec.type == OHACP_AREC_FRAME &&
           rec.seq == f->next[t] && ((rec.aux & OHACP_SREC_VAR) != 0u) == var &&
           (var || rec.len == first->len) && w.pos + var + rec.len <= w.cap) {
        if (var) {
            ohacp_wr_u8(&w, (uint8_t)rec.len);
        }
        ohacp_audio_crypt(&s->sk, e->id, t, rec.seq, buf, (size_t)rec.len);
        ohacp_wr_bytes(&w, buf, rec.len);
        f->next[t]++;
        count++;
    }
    if (count == 0u) {
        return 0; /* scan budget used up before the first frame: next poll */
    }
    r->live_msg[0] = ohacp_audio_hdr_byte(OHACP_KIND_FRAMES, t, (uint8_t)(count - 1u));
    return w.pos;
}

size_t ohacp_dev_fetch_arc(ohacp_dev_t *d, uint8_t t, const ohacp_dev_session_t *s, uint32_t end)
{
    ohacp_dev_fetch_t *f = &d->rec.fetch;
    const ohacp_dev_srec_t *e = &d->rec.srec[f->slot];
    uint8_t buf[OHACP_CFG_ENC_FRAME_MAX], reason;
    unsigned scan = OHACP_DEV_ARC_SCAN;
    ohacp_arec_t rec;
    uint32_t stop = end;
    int found = f->fcur[t].valid ? peek(d, t, &rec, buf, &scan) : 0;
    if (found < 0) {
        return 0;
    }
    if (found && rec.seq <= f->next[t]) {
        if (rec.type == OHACP_AREC_FRAME) {
            return frames(d, t, s, &rec, end, &scan);
        }
        stop = rec_end(&rec, buf) < end ? rec_end(&rec, buf) : end;
        return ohacp_dev_fetch_gap(d, t, rec.aux, stop - f->next[t]);
    }
    if (found && rec.seq < stop) {
        stop = rec.seq;
    }
    reason = (e->arc & OHACP_DEV_ARC_FULL) != 0u && f->next[t] >= e->full_seq[t]
                 ? OHACP_GAP_STORAGE_FULL
                 : OHACP_GAP_NOT_RETAINED;
    return ohacp_dev_fetch_lost(d, t, reason, stop);
}

/* GET_RECORDING_INFO segments [from, below) read from flash, in number order; the last record
 * of each number is its final state. Returns 1 if the page filled up (more), 0 otherwise. */
int ohacp_dev_info_arc(ohacp_dev_t *d, const ohacp_dev_srec_t *e, uint16_t from, uint16_t below,
                       ohacp_wr_t *w, size_t reserve, uint8_t *count)
{
    uint8_t buf[OHACP_CFG_ENC_FRAME_MAX > OHACP_DEV_ARC_SEG_LEN ? OHACP_CFG_ENC_FRAME_MAX
                                                                 : OHACP_DEV_ARC_SEG_LEN];
    ohacp_archive_cursor_t cur;
    ohacp_dev_sseg_t pend, g;
    ohacp_arec_t rec;
    int have = 0, more = 0, last;
    if (e->arc_id == 0u || ohacp_archive_seek(&d->rec.arc, e->arc_id, &cur) != 0) {
        return 0;
    }
    do {
        last = ohacp_archive_next(&d->rec.arc, &cur, &rec, buf, sizeof buf) <= 0;
        if (!last && (!ohacp_dev_arc_seg_get(&rec, buf, &g) || g.seg.number < from ||
                      g.seg.number >= below)) {
            continue;
        }
        if (have && (last || g.seg.number != pend.seg.number)) {
            if (!ohacp_dev_info_seg(d, e, &pend, w, reserve)) {
                more = 1;
                break;
            }
            (*count)++;
        }
        pend = g;
        have = !last;
    } while (!last);
    return more;
}

#endif /* OHACP_DEV_ARCHIVE */
