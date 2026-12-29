/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Storage requests (spec 5.5, 5.6, 6.9): ACK_COMMIT, GET_RECORDING_INFO, DELETE_RECORDING,
 * GRANT_ACCESS (LIST_RECORDINGS: ohacp_dev_store_list.c). Recordings the caller has no access to are NOT_FOUND. */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_msg_storage.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

#define RETAINED_MAX 8u
#define NUMBER_TLV   (OHACP_CFG_CALL_NUMBER ? 3u + OHACP_CALL_NUMBER_MAX : 0u)

int ohacp_dev_store_need_storage(ohacp_dev_t *d, const ohacp_req_t *q, const ohacp_dev_session_t *s)
{
    if ((s->permissions & OHACP_PERM_STORAGE) == 0u) {
        ohacp_dev_respond(d, q, OHACP_ST_NOT_PERMITTED, NULL, 0);
        return 0;
    }
    return 1;
}

void ohacp_dev_ack_commit(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s)
{
    static const uint8_t known[] = {OHACP_TLV_ACK_RANGE};
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_ack_commit_t a;
    ohacp_dev_srec_t *e;
#if OHACP_DEV_ARCHIVE
    int x;
#endif
    if (ohacp_ack_commit_read(q->body, q->body_len, &a) != OHACP_OK) {
        ohacp_dev_respond(d, q, OHACP_ST_INVALID_PARAM, NULL, 0);
        return;
    }
    if (!ohacp_dev_check_body(d, q, 5u + 5u * a.count, known, sizeof known)) {
        return;
    }
#if OHACP_DEV_ARCHIVE
    if ((x = ohacp_dev_idx_find(d, a.recording_id, s)) >= 0) { /* on flash: kept until deleted (spec 5.4) */
#if OHACP_CFG_TWS
        if ((d->rec.aidx[x].flags & OHACP_DEV_ARC_SPLIT) != 0u) {
            ohacp_dev_tws_acked(d, s->slot, q->body, q->body_len);
        }
#endif
        ohacp_dev_respond(d, q, OHACP_ST_OK, NULL, 0);
        return;
    }
#endif
    e = ohacp_dev_store_find(d, a.recording_id, s);
    if (e == NULL && r->rslot != OHACP_DEV_NO_SLOT && r->controller == s->id &&
        r->srec[r->rslot].id == a.recording_id) {
        e = &r->srec[r->rslot]; /* the controller acknowledges its recording (spec 5.5) */
    }
#if OHACP_CFG_TWS
    if (e == NULL && (s->permissions & OHACP_PERM_STORAGE) != 0u) {
        ohacp_dev_tws_acked(d, s->slot, q->body, q->body_len); /* perhaps only the other earbud has it */
    }
#endif
    if (e == NULL) {
        int live = r->npref != 0u && a.recording_id == r->id && r->retention == OHACP_RETAIN_LIVE;
        ohacp_dev_respond(d, q, live ? OHACP_ST_OK : OHACP_ST_NOT_FOUND, NULL, 0); /* LIVE: ignored */
        return;
    }
    ohacp_dev_store_release(d, (uint8_t)(e - r->srec), &a);
#if OHACP_CFG_TWS
    if (e->split) {
        ohacp_dev_tws_acked(d, s->slot, q->body, q->body_len); /* the other earbud frees its part, too */
    }
#endif
    ohacp_dev_respond(d, q, OHACP_ST_OK, NULL, 0);
    ohacp_dev_store_gc(d);
}

/* RETAINED TLVs: runs of stored frames per track (spec 5.6). */
static size_t retained(ohacp_dev_t *d, uint8_t slot, uint8_t *buf, size_t cap)
{
    ohacp_seq_range_t run[OHACP_DEV_TRACKS];
    uint8_t open[OHACP_DEV_TRACKS] = {0}, t, n = 0;
    ohacp_srec_t rec;
    ohacp_wr_t w;
    uint32_t pos = d->rec.spool.base;
    uint16_t sz;
    ohacp_wr_init(&w, buf, cap);
#if OHACP_DEV_ARCHIVE
    if ((d->rec.srec[slot].arc & OHACP_DEV_ARC_ON) != 0u) { /* everything since the start */
#if OHACP_CFG_TWS
        const ohacp_dev_srec_t *e = &d->rec.srec[slot];
        for (n = 0; e->split && n < e->nsegs; n++) { /* only what this earbud captured */
            const ohacp_dev_sseg_t *g = &e->segs[(e->seg_head + n) % OHACP_DEV_SSEG_N];
            for (t = 0; t < ohacp_dev_layout_tracks(g->seg.cfg.layout); t++) {
                run[t].track = t;
                run[t].from = g->seg.first_seq[t];
                run[t].to = g->ended ? g->end_seq[t] : e->end_seq[t];
                if (run[t].to > run[t].from && w.pos + 2u + OHACP_RETAINED_LEN <= cap) {
                    ohacp_retained_write(&w, &run[t]);
                }
            }
        }
        if (e->split) {
            return w.err ? 0u : w.pos;
        }
#endif
        for (t = 0; t < OHACP_DEV_TRACKS; t++) {
            run[t].track = t;
            run[t].from = 0;
            run[t].to = d->rec.srec[slot].end_seq[t];
            if (run[t].to > 0u) {
                ohacp_retained_write(&w, &run[t]);
            }
        }
        return w.err ? 0u : w.pos;
    }
#endif
    ohacp_dev_lock(d);
    while ((sz = ohacp_spool_read(&d->rec.spool, pos, &rec)) > 0u && n < RETAINED_MAX) {
        pos += sz;
        if (rec.slot != slot || rec.track >= OHACP_DEV_TRACKS) {
            continue;
        }
        t = rec.track;
        if (rec.type == OHACP_SREC_FRAME && open[t] && rec.seq == run[t].to) {
            run[t].to++;
            continue;
        }
        if (open[t]) {
            ohacp_retained_write(&w, &run[t]);
            n++;
            open[t] = 0;
        }
        if (rec.type == OHACP_SREC_FRAME) {
            run[t].track = t;
            run[t].from = rec.seq;
            run[t].to = rec.seq + 1u;
            open[t] = 1;
        }
    }
    ohacp_dev_unlock(d);
    for (t = 0; t < OHACP_DEV_TRACKS && n < RETAINED_MAX; t++) {
        if (open[t]) {
            ohacp_retained_write(&w, &run[t]);
            n++;
        }
    }
    return w.err ? 0u : w.pos;
}

int ohacp_dev_info_seg(ohacp_dev_t *d, const ohacp_dev_srec_t *e, const ohacp_dev_sseg_t *g,
                       ohacp_wr_t *w, size_t reserve)
{
    ohacp_seg_record_t rec;
    uint8_t t;
    ohacp_dev_seg_desc(d, &g->seg, &rec.start);
    rec.start.recording_id = e->id;
    rec.end_reason = g->ended ? g->end_reason : 0u;
    for (t = 0; t < OHACP_TRACKS_MAX; t++) {
        rec.end_seq[t] = !g->ended ? OHACP_SEQ_OPEN : t < OHACP_DEV_TRACKS ? g->end_seq[t] : 0u;
    }
    if (w->pos + ohacp_seg_record_len(rec.start.track_count) + reserve > w->cap) {
        return 0;
    }
    ohacp_seg_record_write(w, &rec);
    return 1;
}

void ohacp_dev_recording_info(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s)
{
    uint8_t tlv[RETAINED_MAX * (2u + OHACP_RETAINED_LEN) + NUMBER_TLV], count = 0, more = 0, i;
    ohacp_dev_srec_t *e;
    ohacp_wr_t w;
    size_t tlv_len, hdr_pos;
    uint16_t from;
    if (!ohacp_dev_check_body(d, q, 6, NULL, 0) || !ohacp_dev_store_need_storage(d, q, s)) {
        return;
    }
    from = ohacp_get_u16(q->body + 4);
    if ((e = ohacp_dev_store_find(d, ohacp_get_u32(q->body), s)) == NULL) {
        ohacp_dev_respond(d, q, ohacp_dev_store_missing(d, ohacp_get_u32(q->body), s), NULL, 0);
        return;
    }
    tlv_len = ohacp_dev_number_info(s, e, tlv, sizeof tlv);
    tlv_len += retained(d, (uint8_t)(e - d->rec.srec), tlv + tlv_len, sizeof tlv - tlv_len);
    if (!ohacp_dev_ctl_begin(d, &w)) {
        return;
    }
    ohacp_rsp_write_hdr(&w, q->opcode, q->session, q->seq, OHACP_ST_OK);
    ohacp_wr_u32(&w, e->id);
    hdr_pos = w.pos;
    ohacp_wr_u16(&w, 0); /* more, count */
#if OHACP_DEV_ARCHIVE
    if (e->arc_id != 0u && e->nsegs > 0u && from < e->segs[e->seg_head].seg.number) {
        more = (uint8_t)ohacp_dev_info_arc(d, e, from, e->segs[e->seg_head].seg.number, &w, tlv_len,
                                           &count);
    }
#endif
    for (i = 0; i < e->nsegs && !more; i++) {
        const ohacp_dev_sseg_t *g = &e->segs[(e->seg_head + i) % OHACP_DEV_SSEG_N];
        if (g->seg.number < from) {
            continue;
        }
        if (!ohacp_dev_info_seg(d, e, g, &w, tlv_len)) {
            more = 1;
            break;
        }
        count++;
    }
    ohacp_wr_bytes(&w, tlv, tlv_len);
    if (!w.err) {
        w.p[hdr_pos] = more;
        w.p[hdr_pos + 1u] = count;
    }
    ohacp_dev_ctl_commit(d, &w);
}

void ohacp_dev_delete_recording(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s)
{
    ohacp_dev_srec_t *e;
    if (!ohacp_dev_check_body(d, q, 4, NULL, 0) || !ohacp_dev_store_need_storage(d, q, s)) {
        return;
    }
    if (d->rec.controller != 0u && d->rec.controller != s->id) {
        ohacp_dev_respond(d, q, OHACP_ST_CONTROLLED_BY_OTHER, NULL, 0); /* spec 5.7 */
        return;
    }
#if OHACP_DEV_ARCHIVE
    {
        int x = ohacp_dev_idx_find(d, ohacp_get_u32(q->body), s);
        if (x >= 0) { /* only on flash: no need to read it back */
#if OHACP_CFG_TWS
            if ((d->rec.aidx[x].flags & OHACP_DEV_ARC_SPLIT) != 0u) {
                ohacp_dev_tws_deleted(d, s->slot, d->rec.aidx[x].id);
            }
#endif
            d->rec.aidx[x].flags |= OHACP_DEV_ARC_DEL;
            ohacp_dev_respond(d, q, OHACP_ST_OK, NULL, 0);
            return;
        }
    }
#endif
    if ((e = ohacp_dev_store_find(d, ohacp_get_u32(q->body), s)) == NULL) {
        ohacp_dev_respond(d, q, OHACP_ST_NOT_FOUND, NULL, 0);
    } else if (e->active) {
        ohacp_dev_respond(d, q, OHACP_ST_BAD_STATE, NULL, 0);
    } else {
#if OHACP_CFG_TWS
        if (e->split) {
            ohacp_dev_tws_deleted(d, s->slot, e->id);
        }
#endif
        ohacp_dev_store_delete(d, (uint8_t)(e - d->rec.srec));
        ohacp_dev_respond(d, q, OHACP_ST_OK, NULL, 0);
    }
}

void ohacp_dev_grant_access(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s)
{
    uint8_t id, i;
    if (!ohacp_dev_check_body(d, q, 1, NULL, 0) || !ohacp_dev_store_need_storage(d, q, s)) {
        return;
    }
    id = q->body[0];
    if (id == 0u || id > OHACP_CFG_BIND_SLOTS || !d->bindings[id - 1u].used) {
        ohacp_dev_respond(d, q, OHACP_ST_NOT_FOUND, NULL, 0);
        return;
    }
    for (i = 0; i < OHACP_DEV_SREC_N; i++) {
        ohacp_dev_srec_t *e = &d->rec.srec[i];
        if (ohacp_dev_store_visible(e) && ohacp_dev_store_access(d, e, s)) {
            ohacp_dev_store_set_access(e, (uint8_t)(e->access | (1u << (id - 1u))));
        }
    }
#if OHACP_DEV_ARCHIVE
    for (i = 0; i < OHACP_CFG_ARCHIVE_RECORDINGS; i++) {
        ohacp_dev_aidx_t *x = &d->rec.aidx[i];
        if (ohacp_dev_idx_readable(x, s)) {
            ohacp_dev_idx_set_access(x, (uint8_t)(x->access | (1u << (id - 1u))));
        }
    }
#endif
    ohacp_dev_respond(d, q, OHACP_ST_OK, NULL, 0);
}
