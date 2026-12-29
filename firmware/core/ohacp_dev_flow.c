/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Live flow control (spec 2.6, 4.9, 5.10): bounds live latency (frames older than
 * OHACP_CFG_LIVE_MAX_AGE_MS are dropped as CONGESTION, or skipped when retained for catch-up),
 * downgrades under sustained congestion and reports BUFFER_STATE. Called from ohacp_dev_poll with the lock held.
 */
#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"

/* Age of the first FRAME record of track t before the first boundary, or -1. */
static int32_t first_frame_age(const ohacp_dev_t *d, uint8_t t)
{
    ohacp_qrec_t q;
    uint16_t off = 0, n;
    while ((n = ohacp_dev_q_read(d, off, &q)) > 0u && q.type != OHACP_QREC_BOUNDARY) {
        if (q.type == OHACP_QREC_FRAME && q.track == t) {
            return (uint16_t)((uint16_t)ohacp_dev_now(d) - q.t_ms);
        }
        off = (uint16_t)(off + n);
    }
    return -1;
}

static void buffer_state(ohacp_dev_t *d, uint32_t now, uint8_t level)
{
    ohacp_dev_rec_t *r = &d->rec;
    uint8_t thr = level >= 90u ? 90u : level >= 75u ? 75u : level >= 50u ? 50u : 0u;
    uint8_t body[6];
    ohacp_buffer_state_t st;
    ohacp_wr_t w;
    if (thr < 50u) {
        r->buf_reported = 0;
    }
    if ((thr > r->buf_reported || r->buf_overflow || r->sp_overflow) &&
        (uint32_t)(now - r->buf_event_ms) >= 1000u) {
        st.level = level;
        st.pending_bytes = (uint32_t)r->ring.used + r->spool.ring.used;
        st.flags = (uint8_t)((level >= 75u ? 1u : 0u) |
                             (r->buf_overflow || r->sp_overflow ? 2u : 0u));
        ohacp_wr_init(&w, body, sizeof body);
        ohacp_buffer_state_write(&w, &st);
        ohacp_dev_event(d, OHACP_EV_BUFFER_STATE, r->controller, body, sizeof body);
        r->buf_reported = thr > r->buf_reported ? thr : r->buf_reported;
        r->buf_overflow = 0;
        r->sp_overflow = 0;
        r->buf_event_ms = now;
    }
}

void ohacp_dev_live_poll(ohacp_dev_t *d, uint32_t now)
{
    ohacp_dev_rec_t *r = &d->rec;
    uint32_t dropped = 0;
    uint8_t t, level;
    int32_t age, oldest = -1;
    if (r->controller == 0u) {
        return;
    }
    for (t = 0; t < OHACP_DEV_TRACKS; t++) { /* bounded latency: drop what is too old */
        while ((age = first_frame_age(d, t)) > (int32_t)OHACP_CFG_LIVE_MAX_AGE_MS) {
            dropped += ohacp_dev_q_drop(d, t, 0, OHACP_GAP_CONGESTION);
        }
        oldest = age > oldest ? age : oldest;
    }
    /* Congestion: the queue is filling, frames had to be dropped or skipped, or the oldest
     * unsent frame has waited half the latency limit. The age matters with SPOOL retention,
     * where the queue holds only small references and hardly fills. */
    level = (uint8_t)((uint32_t)r->ring.used * 100u / r->ring.cap);
    if (!OHACP_CFG_RATE_ADAPT) {
        r->congested = 0; /* one configuration per recording: congestion only causes gaps */
    } else if (level >= OHACP_CFG_CONGEST_PCT || dropped > 0u || r->buf_overflow ||
               oldest >= (int32_t)(OHACP_CFG_LIVE_MAX_AGE_MS / 2u)) {
        if (!r->congested) {
            r->congested = 1;
            r->congest_since_ms = now;
        } else if ((uint32_t)(now - r->congest_since_ms) >= OHACP_CFG_DOWNGRADE_AFTER_MS &&
                   (!r->downgraded ||
                    (uint32_t)(now - r->downgrade_ms) >= OHACP_DEV_DOWNGRADE_GAP_MS)) {
            ohacp_dev_downgrade(d);
            r->congested = 0;
        }
    } else {
        r->congested = 0;
    }
    /* BUFFER_STATE reports the fuller of the send queue and the retention store (a full store
     * asks the client to acknowledge, spec 5.5); only the send queue counts as congestion. */
    level = (uint8_t)((uint32_t)r->ring.used * 100u / r->ring.cap);
    if (OHACP_DEV_SPOOL && r->rslot != OHACP_DEV_NO_SLOT && ohacp_spool_level(&r->spool) > level) {
        level = ohacp_spool_level(&r->spool);
    }
    buffer_state(d, now, level);
}
