/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp/ohacp_link.h"

#include <string.h>

void ohacp_frag_init(ohacp_frag_t *f, uint8_t ch, const uint8_t *msg, size_t len)
{
    f->msg = msg;
    f->len = len;
    f->off = 0;
    f->ch = (uint8_t)(ch & 0x3u);
    f->done = 0;
}

size_t ohacp_frag_next(ohacp_frag_t *f, uint8_t low4, uint8_t *out, size_t out_cap)
{
    size_t room, n;
    uint8_t hdr;

    if (f->done || out_cap < 2u) {
        return 0;
    }
    room = out_cap - OHACP_LINK_HDR_LEN;
    n = f->len - f->off;
    if (n > room) {
        n = room;
    }
    hdr = (uint8_t)(((unsigned)f->ch << 4) | (low4 & 0xFu));
    if (f->off == 0u) {
        hdr |= OHACP_LINK_S;
    }
    if (f->off + n == f->len) {
        hdr |= OHACP_LINK_E;
        f->done = 1;
    }
    out[0] = hdr;
    if (n > 0u) {
        memcpy(out + 1, f->msg + f->off, n);
    }
    f->off += n;
    return n + OHACP_LINK_HDR_LEN;
}

void ohacp_reasm_init(ohacp_reasm_t *r, ohacp_reasm_role_t role, ohacp_reasm_slot_t *slots,
                      uint8_t nslots)
{
    r->slots = slots;
    r->nslots = nslots;
    r->role = (uint8_t)role;
    r->clock = 0;
    ohacp_reasm_reset(r);
}

void ohacp_reasm_reset(ohacp_reasm_t *r)
{
    uint8_t i;
    for (i = 0; i < r->nslots; i++) {
        r->slots[i].active = 0;
        r->slots[i].len = 0;
    }
    r->lseq_valid = 0;
    r->lseq_next = 0;
}

static ohacp_reasm_slot_t *find_slot(ohacp_reasm_t *r, uint8_t key)
{
    uint8_t i;
    for (i = 0; i < r->nslots; i++) {
        if (r->slots[i].active && r->slots[i].key == key) {
            return &r->slots[i];
        }
    }
    return NULL;
}

/* An idle slot, else the least recently used one (its unfinished message is dropped). */
static ohacp_reasm_slot_t *claim_slot(ohacp_reasm_t *r, int *evicted)
{
    ohacp_reasm_slot_t *best = NULL;
    uint8_t i;
    *evicted = 0;
    for (i = 0; i < r->nslots; i++) {
        ohacp_reasm_slot_t *s = &r->slots[i];
        if (!s->active) {
            return s;
        }
        if (best == NULL || (uint32_t)(r->clock - s->stamp) > (uint32_t)(r->clock - best->stamp)) {
            best = s;
        }
    }
    *evicted = (best != NULL);
    return best;
}

int ohacp_reasm_push(ohacp_reasm_t *r, const uint8_t *pkt, size_t len, ohacp_msg_view_t *out)
{
    uint8_t hdr, ch, low4, key;
    int dropped = 0, evicted;
    ohacp_reasm_slot_t *slot;
    const uint8_t *frag;
    size_t flen;

    if (len < OHACP_LINK_HDR_LEN) {
        return OHACP_REASM_DROPPED;
    }
    hdr = pkt[0];
    ch = (uint8_t)((hdr >> 4) & 0x3u);
    low4 = (uint8_t)(hdr & 0xFu);
    frag = pkt + 1;
    flen = len - 1u;
    r->clock++;

    if (r->role == OHACP_REASM_FROM_DEVICE) {
        if (r->lseq_valid && low4 != r->lseq_next) {
            ohacp_reasm_reset(r); /* lost packet: every unfinished message is unusable */
            dropped = 1;
        }
        r->lseq_valid = 1;
        r->lseq_next = (uint8_t)((low4 + 1u) & 0xFu);
        key = ch;
    } else {
        key = (uint8_t)((ch << 4) | low4);
    }

    slot = find_slot(r, key);
    if (hdr & OHACP_LINK_S) {
        if (slot != NULL) {
            slot->active = 0; /* previous message never finished */
            dropped = 1;
        }
        if ((hdr & OHACP_LINK_E) != 0u && r->nslots > 0u && flen > r->slots[0].cap) {
            return OHACP_REASM_DROPPED; /* too long, as when it comes in several packets */
        }
        if ((hdr & OHACP_LINK_E) != 0u) { /* single-packet message: zero copy */
            out->ch = ch;
            out->low4 = low4;
            out->data = frag;
            out->len = flen;
            out->dropped = (uint8_t)dropped;
            return OHACP_REASM_COMPLETE;
        }
        slot = claim_slot(r, &evicted);
        if (slot == NULL) {
            return OHACP_REASM_DROPPED;
        }
        dropped |= evicted;
        slot->active = 1;
        slot->key = key;
        slot->len = 0;
    } else if (slot == NULL) {
        return OHACP_REASM_DROPPED; /* continuation without a start */
    }

    if (flen > (size_t)(slot->cap - slot->len)) {
        slot->active = 0; /* message larger than this receiver accepts */
        return OHACP_REASM_DROPPED;
    }
    if (flen > 0u) {
        memcpy(slot->buf + slot->len, frag, flen);
    }
    slot->len = (uint16_t)(slot->len + flen);
    slot->stamp = r->clock;

    if (hdr & OHACP_LINK_E) {
        slot->active = 0;
        out->ch = ch;
        out->low4 = low4;
        out->data = slot->buf;
        out->len = slot->len;
        out->dropped = (uint8_t)dropped;
        return OHACP_REASM_COMPLETE;
    }
    return dropped ? OHACP_REASM_DROPPED : OHACP_REASM_PENDING;
}
