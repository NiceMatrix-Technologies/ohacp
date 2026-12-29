/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Audio queue records and per-track head gaps. Every sequence number of a track is accounted
 * for exactly once, in order: [reported] [head gaps] [queue records] [capture-side gap] [next].
 * Callers hold the lock.
 */
#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"

int ohacp_dev_q_put(ohacp_dev_t *d, uint8_t type, uint8_t track, uint8_t reason, uint16_t len,
                    const uint8_t *payload, uint16_t plen)
{
    uint8_t h[OHACP_QREC_HDR];
    uint16_t t = (uint16_t)ohacp_dev_now(d);
    if (ohacp_ring_free(&d->rec.ring) < (uint32_t)OHACP_QREC_HDR + plen) {
        return 0;
    }
    h[0] = (uint8_t)(((unsigned)type << 4) | (track & 0x0Fu));
    h[1] = reason;
    ohacp_put_u16(h + 2, len);
    ohacp_put_u16(h + 4, t);
    ohacp_ring_put(&d->rec.ring, h, OHACP_QREC_HDR);
    if (plen > 0u) {
        ohacp_ring_put(&d->rec.ring, payload, plen);
    }
    return 1;
}

uint16_t ohacp_dev_q_read(const ohacp_dev_t *d, uint16_t off, ohacp_qrec_t *out)
{
    uint8_t h[OHACP_QREC_HDR];
    if ((uint32_t)off + OHACP_QREC_HDR > d->rec.ring.used) {
        return 0;
    }
    ohacp_ring_get(&d->rec.ring, off, h, OHACP_QREC_HDR);
    out->type = (uint8_t)(h[0] >> 4);
    out->track = (uint8_t)(h[0] & 0x0Fu);
    out->reason = h[1];
    out->len = ohacp_get_u16(h + 2);
    out->t_ms = ohacp_get_u16(h + 4);
    out->off = off;
    if (out->type == OHACP_QREC_FRAME || out->type == OHACP_QREC_ANCHOR ||
        out->type == OHACP_QREC_TOMB) {
        return (uint16_t)(OHACP_QREC_HDR + out->len);
    }
    return OHACP_QREC_HDR;
}

void ohacp_dev_q_tomb(ohacp_dev_t *d, const ohacp_qrec_t *r)
{
    uint8_t h[4];
    uint16_t payload = (r->type == OHACP_QREC_FRAME || r->type == OHACP_QREC_ANCHOR) ? r->len : 0u;
    h[0] = (uint8_t)((OHACP_QREC_TOMB << 4) | r->track);
    h[1] = 0;
    ohacp_put_u16(h + 2, payload);
    ohacp_ring_set(&d->rec.ring, r->off, h, sizeof h);
}

void ohacp_dev_q_pop_tombs(ohacp_dev_t *d)
{
    ohacp_qrec_t r;
    uint16_t n;
    while ((n = ohacp_dev_q_read(d, 0, &r)) > 0u && r.type == OHACP_QREC_TOMB) {
        ohacp_ring_pop(&d->rec.ring, n);
    }
}

void ohacp_dev_headgap_add(ohacp_dev_t *d, uint8_t track, uint32_t seq, uint32_t count,
                           uint8_t reason)
{
    ohacp_dev_track_t *t = &d->rec.tracks[track];
    ohacp_dev_gap_t *last = t->ngaps > 0u ? &t->gaps[t->ngaps - 1u] : NULL;
    if (count == 0u) {
        return;
    }
    if (last != NULL && last->seq + last->count == seq &&
        (last->reason == reason || t->ngaps == OHACP_DEV_HEAD_GAPS)) {
        /* A full list keeps counts exact; the reason may be approximate, but frames retained
         * for catch-up (SKIP) are never reported as lost: the merged range is skipped. */
        if (reason == OHACP_DEV_GAP_SKIP) {
            last->reason = OHACP_DEV_GAP_SKIP;
        }
        last->count += count;
        return;
    }
    if (t->ngaps < OHACP_DEV_HEAD_GAPS) {
        t->gaps[t->ngaps].seq = seq;
        t->gaps[t->ngaps].count = count;
        t->gaps[t->ngaps].reason = reason;
        t->ngaps++;
    } else if (last != NULL) {
        if (reason == OHACP_DEV_GAP_SKIP) {
            last->reason = OHACP_DEV_GAP_SKIP;
        }
        last->count += count;
    }
}

uint32_t ohacp_dev_track_qseq(const ohacp_dev_t *d, uint8_t track)
{
    const ohacp_dev_track_t *t = &d->rec.tracks[track];
    uint32_t s = t->send_seq;
    uint8_t i;
    for (i = 0; i < t->ngaps; i++) {
        s += t->gaps[i].count;
    }
    return s;
}

uint32_t ohacp_dev_q_drop(ohacp_dev_t *d, uint8_t track, int all, uint8_t reason)
{
    ohacp_qrec_t r;
    uint16_t off = 0, n;
    uint32_t seq = ohacp_dev_track_qseq(d, track), frames = 0;
    while ((n = ohacp_dev_q_read(d, off, &r)) > 0u && r.type != OHACP_QREC_BOUNDARY) {
        if (r.type != OHACP_QREC_TOMB && r.track == track) {
            if (r.type == OHACP_QREC_GAP) {
                ohacp_dev_headgap_add(d, track, seq, r.len, r.reason);
                seq += r.len;
            } else if (r.type == OHACP_QREC_FRAME) {
                /* a retained frame is skipped (fetched later), an inline one is lost */
                ohacp_dev_headgap_add(d, track, seq, 1,
                                      r.reason == OHACP_QREF ? OHACP_DEV_GAP_SKIP : reason);
                seq++;
                frames++;
            }
            ohacp_dev_q_tomb(d, &r);
            if (r.type == OHACP_QREC_FRAME && !all) {
                break;
            }
        }
        off = (uint16_t)(off + n);
    }
    ohacp_dev_q_pop_tombs(d);
    return frames;
}

int ohacp_dev_flush_capture_gap(ohacp_dev_t *d, uint8_t track)
{
    ohacp_dev_track_t *t = &d->rec.tracks[track];
    while (t->ovf_count > 0u) {
        uint16_t chunk = t->ovf_count > 0xFFFFu ? 0xFFFFu : (uint16_t)t->ovf_count;
        if (!ohacp_dev_q_put(d, OHACP_QREC_GAP, track, t->ovf_reason, chunk, NULL, 0)) {
            return 0;
        }
        t->ovf_seq += chunk;
        t->ovf_count -= chunk;
    }
    return 1;
}
