/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * The recording state between two earbuds (ADR-0017): the primary tells what it records, the
 * secondary's recording state follows it without capturing. The role switch itself is in
 * ohacp_dev_tws_switch.c.
 *
 * REC message: flags u8, recording id u32, access u8, floor u8, next segment u16, next frame per
 * track u32 x 2, start UTC s u32, UTC us u64 (0 unknown), then the START_RECORDING body
 * (retention, flags, preferences) unless the recording has ended.
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

#if OHACP_CFG_TWS

#define REC_RUNNING   0x01u
#define REC_CAPTURING 0x02u
#define REC_EXACT     0x04u /* that earbud has stopped capturing: the frame numbers are final */
#define REC_POLICY    0x08u /* started by the capture policy */
#define REC_CALL_DONE 0x10u /* rec.auto_done: nothing starts by itself any more in this call */
#define REC_HDR_LEN   29u

/* ---- telling the other earbud ---- */

void ohacp_dev_tws_rec_write(ohacp_dev_t *d, ohacp_wr_t *w)
{
    const ohacp_dev_rec_t *r = &d->rec;
    const ohacp_dev_srec_t *e;
    ohacp_dev_tws_t *t = &d->tws;
    ohacp_start_req_t req;
    int primary = t->role == OHACP_TWS_PRIMARY && !t->resume;
    int running = r->state != OHACP_RECSTATE_STOPPED && !ohacp_dev_measuring(d); /* that is not handed over */
    uint32_t seq[OHACP_DEV_TRACKS];
    uint64_t utc_us = 0;
    uint8_t flags, i;
    ohacp_dev_lock(d);
    e = ohacp_dev_store_cur(d);
    for (i = 0; i < OHACP_DEV_TRACKS; i++) {
        seq[i] = primary ? r->tracks[i].cap_seq : t->seq[i];
    }
    flags = (uint8_t)((running ? REC_RUNNING : 0u) | (r->by_policy ? REC_POLICY : 0u) |
                      ((primary ? r->capturing : t->cap) ? REC_CAPTURING : 0u) |
                      (!primary && t->tell_exact ? REC_EXACT : 0u) |
                      (ohacp_dev_auto_done(d) ? REC_CALL_DONE : 0u));
    ohacp_dev_unlock(d);
    if (d->utc_valid) {
        utc_us = (uint64_t)((int64_t)ohacp_dev_now_us(d) + d->utc_offset_us);
    }
    ohacp_wr_u8(w, flags);
    ohacp_wr_u32(w, r->id);
    ohacp_wr_u8(w, e != NULL ? e->access : t->access);
    ohacp_wr_u8(w, r->floor);
    ohacp_wr_u16(w, r->next_segment);
    for (i = 0; i < OHACP_DEV_TRACKS; i++) {
        ohacp_wr_u32(w, seq[i]);
    }
    ohacp_wr_u32(w, e != NULL ? ohacp_dev_clock_start(e) : t->start_utc_s);
    ohacp_wr_u64(w, utc_us);
    if (running) {
        req.retention = r->retention;
        req.flags = r->flags;
        req.count = r->npref;
        memcpy(req.prefs, r->prefs, sizeof req.prefs);
        ohacp_start_req_write(w, &req);
#if OHACP_CFG_CALL_NUMBER
        if (r->number.len > 0u) {
            uint8_t n[1u + OHACP_CALL_NUMBER_MAX];
            ohacp_wr_bytes(w, n, ohacp_dev_number_put(&r->number, n));
        }
#endif
    }
    t->sent_ms = ohacp_dev_now(d);
    t->sent_id = r->id;
    t->sent_segment = r->next_segment;
    t->sent_state = r->state;
    t->sent_done = ohacp_dev_auto_done(d);
}

/* ---- following the other earbud ---- */

void ohacp_dev_tws_finish_here(ohacp_dev_t *d)
{
    d->tws.resume = 0;
    d->tws.cap = 0;
    if (d->rec.state != OHACP_RECSTATE_STOPPED) {
        ohacp_dev_rec_finish(d, OHACP_SEGEND_CALL_END, OHACP_RECREASON_CALL_END, NULL);
    }
}

int ohacp_dev_tws_rec_read(ohacp_dev_t *d, const uint8_t *p, size_t len)
{
    ohacp_dev_rec_t *r = &d->rec;
    ohacp_dev_tws_t *t = &d->tws;
    ohacp_start_req_t req;
    ohacp_rd_t rd;
    uint32_t id, seq[OHACP_DEV_TRACKS], start_utc_s;
    uint8_t flags, access, floor, i;
    uint16_t next_segment;
    uint64_t utc_us;
    if (t->role == OHACP_TWS_PRIMARY && !t->resume) {
        return 0; /* this earbud records: the other one was late */
    }
    ohacp_rd_init(&rd, p, len);
    flags = ohacp_rd_u8(&rd);
    id = ohacp_rd_u32(&rd);
    access = ohacp_rd_u8(&rd);
    floor = ohacp_rd_u8(&rd);
    next_segment = ohacp_rd_u16(&rd);
    for (i = 0; i < OHACP_DEV_TRACKS; i++) {
        seq[i] = ohacp_rd_u32(&rd);
    }
    start_utc_s = ohacp_rd_u32(&rd);
    utc_us = ohacp_rd_u64(&rd);
    if (rd.err || ((flags & REC_RUNNING) != 0u &&
                   (ohacp_start_req_read(p + REC_HDR_LEN, len - REC_HDR_LEN, &req) != OHACP_OK ||
                    floor >= req.count))) {
        return 0;
    }
    t->known = 1;
    ohacp_dev_auto_done_set(d, (flags & REC_CALL_DONE) != 0u);
    if (utc_us != 0u) {
        ohacp_dev_clock_set(d, utc_us);
    }
    if ((flags & REC_RUNNING) == 0u) {
        ohacp_dev_tws_finish_here(d);
        return 1;
    }
    if (r->state != OHACP_RECSTATE_STOPPED && r->id != id) {
        uint8_t resume = t->resume;
        ohacp_dev_tws_finish_here(d);
        t->resume = resume;
    }
    ohacp_dev_lock(d);
    if (r->state == OHACP_RECSTATE_STOPPED) {
        memset(r->tracks, 0, sizeof r->tracks);
        r->rslot = OHACP_DEV_NO_SLOT; /* gets one when this earbud captures a part of it */
        r->send_valid = 0;
        r->downgraded = 0;
        r->congested = 0;
        r->buf_reported = 0;
        r->controller = 0;
    }
    r->state = OHACP_RECSTATE_ARMED;
    r->id = id;
    r->retention = req.retention;
    r->flags = req.flags;
    r->npref = req.count;
    memcpy(r->prefs, req.prefs, sizeof req.prefs);
    r->floor = floor;
    r->next_segment = next_segment;
    r->by_policy = (flags & REC_POLICY) != 0u;
#if OHACP_CFG_CALL_NUMBER
    {
        size_t at = REC_HDR_LEN + 3u + OHACP_STREAM_CONFIG_LEN * (size_t)req.count;
        ohacp_dev_number_get(&r->number, p + at, len - at);
        r->number_closed = 0;
    }
#endif
    ohacp_dev_unlock(d);
    t->cap = (flags & REC_CAPTURING) != 0u;
    t->exact = (flags & REC_EXACT) != 0u;
    t->access = access;
    memcpy(t->seq, seq, sizeof seq);
    t->start_utc_s = start_utc_s;
    t->at_ms = ohacp_dev_now(d);
    return 1;
}

#endif /* OHACP_CFG_TWS */
