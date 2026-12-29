/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp/ohacp_spool.h"

#include <string.h>

#include "ohacp/ohacp_wire.h"

void ohacp_spool_init(ohacp_spool_t *s, uint8_t *buf, uint16_t cap)
{
    memset(s, 0, sizeof *s);
    ohacp_ring_init(&s->ring, buf, cap);
}

void ohacp_spool_clear(ohacp_spool_t *s)
{
    s->base += s->ring.used;
    ohacp_ring_clear(&s->ring);
    memset(s->bytes, 0, sizeof s->bytes);
    memset(s->held, 0, sizeof s->held);
    s->has_last = 0;
}

uint32_t ohacp_spool_end(const ohacp_spool_t *s)
{
    return s->base + s->ring.used;
}

uint8_t ohacp_spool_level(const ohacp_spool_t *s)
{
    return (uint8_t)(s->ring.cap == 0u ? 0u : (uint32_t)s->ring.used * 100u / s->ring.cap);
}

static uint16_t rec_size(const ohacp_srec_t *r)
{
    return (uint16_t)(OHACP_SPOOL_HDR + (r->type == OHACP_SREC_GAP ? 0u : r->len));
}

uint16_t ohacp_spool_read(const ohacp_spool_t *s, uint32_t pos, ohacp_srec_t *out)
{
    uint8_t h[OHACP_SPOOL_HDR];
    uint32_t off = pos - s->base;
    uint16_t size;
    if (off >= s->ring.used || off + OHACP_SPOOL_HDR > s->ring.used) {
        return 0;
    }
    ohacp_ring_get(&s->ring, (uint16_t)off, h, OHACP_SPOOL_HDR);
    out->hold = (uint8_t)(h[0] >> 7);
    out->type = (uint8_t)((h[0] >> 4) & 7u);
    out->slot = (uint8_t)((h[0] >> 2) & 3u);
    out->track = (uint8_t)(h[0] & 3u);
    out->aux = h[1];
    out->len = ohacp_get_u16(h + 2);
    out->seq = ohacp_get_u32(h + 4);
    out->pos = pos;
    size = rec_size(out);
    return off + size <= s->ring.used ? size : 0u;
}

static void write_hdr(ohacp_spool_t *s, const ohacp_srec_t *r)
{
    uint8_t h[OHACP_SPOOL_HDR];
    h[0] = (uint8_t)((r->hold ? 0x80u : 0u) | ((unsigned)(r->type & 7u) << 4) |
                     ((r->slot & 3u) << 2) | (r->track & 3u));
    h[1] = r->aux;
    ohacp_put_u16(h + 2, r->len);
    ohacp_put_u32(h + 4, r->seq);
    ohacp_ring_set(&s->ring, (uint16_t)(r->pos - s->base), h, OHACP_SPOOL_HDR);
}

void ohacp_spool_payload(const ohacp_spool_t *s, const ohacp_srec_t *r, uint8_t *dst)
{
    ohacp_ring_get(&s->ring, (uint16_t)(r->pos - s->base + OHACP_SPOOL_HDR), dst, r->len);
}

void ohacp_spool_set_aux(ohacp_spool_t *s, const ohacp_srec_t *r, uint8_t aux)
{
    ohacp_srec_t c = *r;
    c.aux = aux;
    write_hdr(s, &c);
}

void ohacp_spool_unhold(ohacp_spool_t *s, const ohacp_srec_t *r, int durable)
{
    ohacp_srec_t c = *r;
    if (!c.hold) {
        return;
    }
    c.hold = 0;
    s->held[c.slot] -= rec_size(&c);
    if (durable && c.type == OHACP_SREC_FRAME) {
        c.aux = (uint8_t)(c.aux | OHACP_SREC_SENT);
    }
    write_hdr(s, &c);
}

void ohacp_spool_hold_slot(ohacp_spool_t *s, uint8_t slot, int on)
{
    uint8_t bit = (uint8_t)(1u << (slot & 3u));
    s->hold_mask = (uint8_t)(on ? (s->hold_mask | bit) : (s->hold_mask & ~bit));
}

static void pop_head(ohacp_spool_t *s, const ohacp_srec_t *r, uint16_t size)
{
    if (r->type != OHACP_SREC_TOMB) {
        s->bytes[r->slot] -= size;
        if (r->type == OHACP_SREC_FRAME) {
            s->evicted++;
        }
    }
    ohacp_ring_pop(&s->ring, size);
    s->base += size;
    if (s->ring.used == 0u || (uint32_t)(s->last - s->base) >= s->ring.used) {
        s->has_last = 0;
    }
}

/* Frees head records that may go: always TOMBs; for room, also SENT frames and gap markers. */
static void reclaim(ohacp_spool_t *s, uint32_t need)
{
    ohacp_srec_t r;
    uint16_t n;
    while ((n = ohacp_spool_read(s, s->base, &r)) > 0u) {
        int evictable = !r.hold && (r.type == OHACP_SREC_GAP ||
                                    (r.type == OHACP_SREC_FRAME && (r.aux & OHACP_SREC_SENT) != 0u));
        if (r.type != OHACP_SREC_TOMB && (ohacp_ring_free(&s->ring) >= need || !evictable)) {
            break;
        }
        pop_head(s, &r, n);
    }
}

static int append(ohacp_spool_t *s, ohacp_srec_t *r, const uint8_t *payload)
{
    uint16_t size = rec_size(r);
    if ((uint32_t)size > s->ring.cap) {
        return 0;
    }
    reclaim(s, size);
    if (ohacp_ring_free(&s->ring) < size) {
        return 0;
    }
    r->pos = ohacp_spool_end(s);
    r->hold = (uint8_t)(((unsigned)s->hold_mask >> (r->slot & 3u)) & 1u);
    ohacp_ring_put(&s->ring, "\0\0\0\0\0\0\0\0", OHACP_SPOOL_HDR);
    write_hdr(s, r);
    if (r->type == OHACP_SREC_FRAME && r->len > 0u) {
        ohacp_ring_put(&s->ring, payload, r->len);
    }
    s->bytes[r->slot] += size;
    if (r->hold) {
        s->held[r->slot] += size;
    }
    s->last = r->pos;
    s->has_last = 1;
    return 1;
}

int ohacp_spool_put_frame(ohacp_spool_t *s, uint8_t slot, uint8_t track, uint32_t seq,
                          uint8_t aux, const uint8_t *data, uint16_t len, uint32_t *pos)
{
    ohacp_srec_t r;
    r.type = OHACP_SREC_FRAME;
    r.slot = slot;
    r.track = track;
    r.aux = aux;
    r.len = len;
    r.seq = seq;
    if (!append(s, &r, data)) {
        return 0;
    }
    if (pos != NULL) {
        *pos = r.pos;
    }
    return 1;
}

uint32_t ohacp_spool_put_gap(ohacp_spool_t *s, uint8_t slot, uint8_t track, uint32_t seq,
                             uint32_t count, uint8_t reason)
{
    ohacp_srec_t r;
    uint32_t room;
    if (count == 0u) {
        return 0;
    }
    if (s->has_last && ohacp_spool_read(s, s->last, &r) > 0u && r.type == OHACP_SREC_GAP &&
        r.slot == slot && r.track == track && r.aux == reason && r.seq + r.len == seq &&
        r.len < 0xFFFFu && r.hold == (((unsigned)s->hold_mask >> (slot & 3u)) & 1u)) {
        room = 0xFFFFu - r.len;
        if (count > room) {
            count = room;
        }
        r.len = (uint16_t)(r.len + count);
        write_hdr(s, &r);
        return count;
    }
    r.type = OHACP_SREC_GAP;
    r.slot = slot;
    r.track = track;
    r.aux = reason;
    r.len = (uint16_t)(count > 0xFFFFu ? 0xFFFFu : count);
    r.seq = seq;
    return append(s, &r, NULL) ? r.len : 0u;
}

static void tomb(ohacp_spool_t *s, ohacp_srec_t *r)
{
    s->bytes[r->slot] -= rec_size(r);
    if (r->hold) {
        s->held[r->slot] -= rec_size(r);
    }
    if (r->type == OHACP_SREC_GAP) {
        r->len = 0; /* a released gap keeps no payload */
    }
    r->type = OHACP_SREC_TOMB;
    r->hold = 0;
    write_hdr(s, r);
}

void ohacp_spool_release(ohacp_spool_t *s, uint8_t slot, uint8_t track, uint32_t from,
                         uint32_t to)
{
    ohacp_srec_t r;
    uint32_t pos = s->base, end;
    uint16_t n;
    while ((n = ohacp_spool_read(s, pos, &r)) > 0u) {
        if (r.type != OHACP_SREC_TOMB && !r.hold && r.slot == slot && r.track == track) {
            end = r.seq + (r.type == OHACP_SREC_GAP ? r.len : 1u);
            if (r.seq >= from && end <= to) {
                tomb(s, &r);
            } else if (r.type == OHACP_SREC_GAP && r.seq >= from && r.seq < to) {
                r.len = (uint16_t)(end - to); /* acknowledged head of the gap */
                r.seq = to;
                write_hdr(s, &r);
            } else if (r.type == OHACP_SREC_GAP && end > from && end <= to && r.seq < from) {
                r.len = (uint16_t)(from - r.seq); /* acknowledged tail of the gap */
                write_hdr(s, &r);
            }
        }
        pos += n;
    }
    reclaim(s, 0);
}

void ohacp_spool_release_slot(ohacp_spool_t *s, uint8_t slot)
{
    ohacp_srec_t r;
    uint32_t pos = s->base;
    uint16_t n;
    while ((n = ohacp_spool_read(s, pos, &r)) > 0u) {
        if (r.type != OHACP_SREC_TOMB && r.slot == slot) {
            tomb(s, &r);
        }
        pos += n;
    }
    reclaim(s, 0);
}
