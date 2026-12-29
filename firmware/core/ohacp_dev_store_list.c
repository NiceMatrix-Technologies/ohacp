/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* LIST_RECORDINGS (spec 5.6): the recording table, then recordings only in the compact index
 * (ARCHIVE). Recordings the caller has no access to are not listed. */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_msg_storage.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

static void entry(const ohacp_dev_t *d, const ohacp_dev_srec_t *e, ohacp_rec_entry_t *out)
{
    memset(out, 0, sizeof *out);
    out->recording_id = e->id;
    out->state = e->active ? d->rec.state : OHACP_RECSTATE_STOPPED;
    out->retention = e->retention;
    out->layout = e->layout;
    out->track_count = ohacp_dev_layout_tracks(e->layout);
    out->segments = e->nsegs_total;
    out->start_utc_s = ohacp_dev_clock_start(e);
    out->duration_ms = ohacp_dev_store_duration_ms(d, e);
    out->stored_bytes = d->rec.spool.bytes[e - d->rec.srec];
#if OHACP_DEV_ARCHIVE
    if (e->arc_id != 0u) {
        out->stored_bytes = ohacp_archive_bytes_of(&d->rec.arc, e->arc_id);
    }
#endif
}

void ohacp_dev_list_recordings(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s)
{
    ohacp_rec_entry_t rec;
    ohacp_wr_t w;
    uint16_t start, total = 0, idx = 0;
    uint8_t max, count = 0, i;
#if OHACP_DEV_ARCHIVE
    uint16_t k;
#endif
    size_t count_pos;
    if (!ohacp_dev_check_body(d, q, 3, NULL, 0) || !ohacp_dev_store_need_storage(d, q, s)) {
        return;
    }
    start = ohacp_get_u16(q->body);
    max = q->body[2];
    for (i = 0; i < OHACP_DEV_SREC_N; i++) {
        total = (uint16_t)(total + (ohacp_dev_store_visible(&d->rec.srec[i]) &&
                                    ohacp_dev_store_access(d, &d->rec.srec[i], s)));
    }
#if OHACP_DEV_ARCHIVE
    for (k = 0; k < OHACP_CFG_ARCHIVE_RECORDINGS; k++) {
        total = (uint16_t)(total + ohacp_dev_idx_readable(&d->rec.aidx[k], s));
    }
#endif
    if (!ohacp_dev_ctl_begin(d, &w)) {
        return;
    }
    ohacp_rsp_write_hdr(&w, q->opcode, q->session, q->seq, OHACP_ST_OK);
    ohacp_wr_u16(&w, total);
    count_pos = w.pos;
    ohacp_wr_u8(&w, 0);
    for (i = 0; i < OHACP_DEV_SREC_N; i++) {
        const ohacp_dev_srec_t *e = &d->rec.srec[i];
        if (!ohacp_dev_store_visible(e) || !ohacp_dev_store_access(d, e, s)) {
            continue;
        }
        if (idx++ >= start && count < max && w.pos + OHACP_REC_ENTRY_LEN <= w.cap) {
            entry(d, e, &rec);
            ohacp_rec_entry_write(&w, &rec);
            count++;
        }
    }
#if OHACP_DEV_ARCHIVE
    for (k = 0; k < OHACP_CFG_ARCHIVE_RECORDINGS; k++) {
        if (ohacp_dev_idx_readable(&d->rec.aidx[k], s) && idx++ >= start && count < max &&
            w.pos + OHACP_REC_ENTRY_LEN <= w.cap) {
            ohacp_dev_idx_entry(d, &d->rec.aidx[k], &rec);
            ohacp_rec_entry_write(&w, &rec);
            count++;
        }
    }
#endif
    if (!w.err) {
        w.p[count_pos] = count;
    }
    ohacp_dev_ctl_commit(d, &w);
}

