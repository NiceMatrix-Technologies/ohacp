/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Control transmit queue and the link packet scheduler (spec 2.4-2.6). Messages are stored
 * back to back as [len u16 LE][message]; the front message is fragmented in place and removed
 * once its last fragment is out. Control always goes first, then live audio, then catch-up
 * (fragments of different channels may interleave, spec 2.4).
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_msg_session.h"
#include "ohacp/ohacp_registry.h"

#define LEN_BYTES 2u

void ohacp_dev_txq_reset(ohacp_dev_t *d)
{
    d->ctlq_len = 0;
    d->frag_active = 0;
    d->lseq = 0;
}

int ohacp_dev_ctl_begin(ohacp_dev_t *d, ohacp_wr_t *w)
{
    size_t free_bytes = sizeof d->ctlq - d->ctlq_len, cap;
    if (!d->connected || free_bytes < LEN_BYTES + OHACP_EVT_HDR_LEN) {
        return 0;
    }
    cap = free_bytes - LEN_BYTES;
    if (cap > OHACP_DEV_TX_MAX) {
        cap = OHACP_DEV_TX_MAX;
    }
    ohacp_wr_init(w, d->ctlq + d->ctlq_len + LEN_BYTES, cap);
    return 1;
}

void ohacp_dev_ctl_commit(ohacp_dev_t *d, const ohacp_wr_t *w)
{
    if (w->err || w->pos == 0u) {
        return;
    }
    ohacp_put_u16(d->ctlq + d->ctlq_len, (uint16_t)w->pos);
    d->ctlq_len = (uint16_t)(d->ctlq_len + LEN_BYTES + w->pos);
    if (d->port.tx_ready != NULL) {
        d->port.tx_ready(d->port.user);
    }
}

void ohacp_dev_respond(ohacp_dev_t *d, const ohacp_req_t *q, uint8_t status, const uint8_t *body,
                       size_t body_len)
{
    ohacp_wr_t w;
    if (!ohacp_dev_ctl_begin(d, &w)) {
        return;
    }
    ohacp_rsp_write_hdr(&w, q->opcode, q->session, q->seq, status);
    ohacp_wr_bytes(&w, body, body_len);
    ohacp_dev_ctl_commit(d, &w);
}

void ohacp_dev_event(ohacp_dev_t *d, uint8_t code, uint8_t session, const uint8_t *body,
                     size_t body_len)
{
    ohacp_wr_t w;
    if (!ohacp_dev_ctl_begin(d, &w)) {
        return;
    }
    ohacp_evt_write_hdr(&w, code, session);
    ohacp_wr_bytes(&w, body, body_len);
    ohacp_dev_ctl_commit(d, &w);
}

static void pop_front(ohacp_dev_t *d)
{
    uint16_t n = (uint16_t)(LEN_BYTES + ohacp_get_u16(d->ctlq));
    memmove(d->ctlq, d->ctlq + n, (size_t)(d->ctlq_len - n));
    d->ctlq_len = (uint16_t)(d->ctlq_len - n);
}

size_t ohacp_dev_tx_next(ohacp_dev_t *d, uint8_t *out, size_t out_cap)
{
    size_t n = 0;
    unsigned tries;
    if (!d->connected || out_cap < 2u) {
        return 0;
    }
    if (out_cap > (size_t)d->att_mtu - 3u) {
        out_cap = (size_t)d->att_mtu - 3u;
    }
    if (!d->frag_active && d->ctlq_len > 0u) {
        ohacp_frag_init(&d->frag, OHACP_CH_CONTROL, d->ctlq + LEN_BYTES, ohacp_get_u16(d->ctlq));
        d->frag_active = 1;
    }
    /* A few attempts: the live sender may first consume a segment boundary (which queues
     * control events or nothing) before audio of the next segment is ready. */
    for (tries = 0; tries < 3u && !d->frag_active && n == 0u; tries++) {
        n = ohacp_dev_live_next(d, out, out_cap, d->lseq);
        if (n == 0u && d->ctlq_len > 0u) { /* the live sender queued segment events */
            ohacp_frag_init(&d->frag, OHACP_CH_CONTROL, d->ctlq + LEN_BYTES, ohacp_get_u16(d->ctlq));
            d->frag_active = 1;
        }
    }
    if (OHACP_DEV_SPOOL && !d->frag_active && n == 0u) { /* catch-up: what is left */
        n = ohacp_dev_bulk_next(d, out, out_cap, d->lseq);
        if (n == 0u && d->ctlq_len > 0u) { /* FETCH_DONE */
            ohacp_frag_init(&d->frag, OHACP_CH_CONTROL, d->ctlq + LEN_BYTES, ohacp_get_u16(d->ctlq));
            d->frag_active = 1;
        }
    }
    if (d->frag_active) {
        n = ohacp_frag_next(&d->frag, d->lseq, out, out_cap);
        if (d->frag.done) {
            d->frag_active = 0;
            pop_front(d);
        }
    }
    if (n > 0u) {
        d->lseq = (uint8_t)((d->lseq + 1u) & 0x0Fu);
    }
    return n;
}
