/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Offline recording (ARCHIVE, ADR-0010): mounting the flash log at ohacp_dev_init(), rebuilding
 * the recording table from it, and the record payloads shared with the flash writer
 * (ohacp_dev_archive_mig.c) and the readers (ohacp_dev_fetch_arc.c).
 *
 * Payloads (format version 1, little endian):
 *   META    wire id u32, start UTC s u32, layout u8, access u8, binding tag u16 x 8
 *   ACCESS  access u8, binding tag u16 x 8 (replaces the set of META)
 *   SEG_START / SEG_END (seq = segment number): number u16, reason u8, pref u8, config 5 bytes,
 *           anchor_valid u8, first_seq u32 x 2, anchor_us u64 x 2, end_reason u8, end_seq u32 x 2
 *           (SEG_END: the segment ended; the last record of a number wins)
 *   FRAME   aux u8 = OHACP_SREC_VAR or 0, seq, the encoded frame
 *   GAP     aux u8 = reason, seq, count u16
 *   START   UTC s u32: the start was learned, or moved to the first call, after META was written
 *   NUMBER  direction u8, digits (spec 5.12)
 *   STOP    no payload
 * A binding tag identifies the binding that held a slot (spec 6.9): after a re-bind into the same
 * slot the tag differs and the old access bit is dropped at mount.
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"

#if OHACP_DEV_ARCHIVE

#define TAGS 8u

static uint16_t binding_tag(const ohacp_dev_t *d, uint8_t slot)
{
    uint32_t h = 2166136261u;
    uint8_t i;
    for (i = 0; i < sizeof d->bindings[slot].key; i++) {
        h = (h ^ d->bindings[slot].key[i]) * 16777619u;
    }
    h = (h ^ (h >> 16)) & 0xFFFFu;
    return (uint16_t)(h == 0u ? 1u : h);
}

static size_t put_access(const ohacp_dev_t *d, uint8_t access, uint8_t *out)
{
    uint8_t i;
    out[0] = access;
    for (i = 0; i < TAGS; i++) {
        uint16_t tag = 0;
        if (i < OHACP_CFG_BIND_SLOTS && (((unsigned)access >> i) & 1u) != 0u && d->bindings[i].used) {
            tag = binding_tag(d, i);
        }
        ohacp_put_u16(out + 1u + 2u * i, tag);
    }
    return 1u + 2u * TAGS;
}

/* Keeps only access bits whose binding is still the one that was granted. */
static uint8_t get_access(const ohacp_dev_t *d, const uint8_t *in)
{
    uint8_t i, access = 0;
    for (i = 0; i < TAGS && i < OHACP_CFG_BIND_SLOTS; i++) {
        if ((((unsigned)in[0] >> i) & 1u) != 0u && d->bindings[i].used &&
            ohacp_get_u16(in + 1u + 2u * i) == binding_tag(d, i)) {
            access |= (uint8_t)(1u << i);
        }
    }
    return access;
}

size_t ohacp_dev_arc_meta(const ohacp_dev_t *d, const ohacp_dev_srec_t *e, uint8_t *out)
{
    ohacp_put_u32(out, e->id);
    ohacp_put_u32(out + 4, ohacp_dev_clock_start(e));
    out[8] = e->layout;
    return 9u + put_access(d, e->access, out + 9);
}

size_t ohacp_dev_arc_access(const ohacp_dev_t *d, const ohacp_dev_srec_t *e, uint8_t *out)
{
    return put_access(d, e->access, out);
}

size_t ohacp_dev_arc_access_bits(const ohacp_dev_t *d, uint8_t access, uint8_t *out)
{
    return put_access(d, access, out);
}

uint8_t ohacp_dev_arc_seg_state(const ohacp_dev_sseg_t *g)
{
    return (uint8_t)(1u | (g->ended ? 2u : 0u) | (uint8_t)(g->seg.anchor_valid << 2));
}

size_t ohacp_dev_arc_seg_put(const ohacp_dev_sseg_t *g, uint8_t *out)
{
    const ohacp_dev_seg_t *s = &g->seg;
    uint8_t t, *p = out;
    ohacp_put_u16(p, s->number);
    p[2] = s->reason;
    p[3] = s->pref;
    p[4] = s->cfg.layout;
    p[5] = s->cfg.codec;
    p[6] = s->cfg.rate;
    p[7] = s->cfg.duration;
    p[8] = s->cfg.kbps;
    p[9] = s->anchor_valid;
    p += 10;
    for (t = 0; t < OHACP_DEV_TRACKS; t++, p += 12) {
        ohacp_put_u32(p, s->first_seq[t]);
        ohacp_put_u32(p + 4, (uint32_t)s->anchor_us[t]);
        ohacp_put_u32(p + 8, (uint32_t)(s->anchor_us[t] >> 32));
    }
    p[0] = g->end_reason;
    for (t = 0; t < OHACP_DEV_TRACKS; t++) {
        ohacp_put_u32(p + 1u + 4u * t, g->end_seq[t]);
    }
    return OHACP_DEV_ARC_SEG_LEN;
}

int ohacp_dev_arc_seg_get(const ohacp_arec_t *rec, const uint8_t *in, ohacp_dev_sseg_t *g)
{
    ohacp_dev_seg_t *s = &g->seg;
    const uint8_t *p = in;
    uint8_t t;
    if ((rec->type != OHACP_AREC_SEG_START && rec->type != OHACP_AREC_SEG_END) ||
        rec->len != OHACP_DEV_ARC_SEG_LEN) {
        return 0;
    }
    memset(g, 0, sizeof *g);
    s->number = ohacp_get_u16(p);
    s->reason = p[2];
    s->pref = p[3];
    s->cfg.layout = p[4];
    s->cfg.codec = p[5];
    s->cfg.rate = p[6];
    s->cfg.duration = p[7];
    s->cfg.kbps = p[8];
    s->anchor_valid = p[9];
    p += 10;
    for (t = 0; t < OHACP_DEV_TRACKS; t++, p += 12) {
        s->first_seq[t] = ohacp_get_u32(p);
        s->anchor_us[t] = ohacp_get_u32(p + 4) | ((uint64_t)ohacp_get_u32(p + 8) << 32);
    }
    g->ended = rec->type == OHACP_AREC_SEG_END;
    g->end_reason = p[0];
    for (t = 0; t < OHACP_DEV_TRACKS; t++) {
        g->end_seq[t] = ohacp_get_u32(p + 1u + 4u * t);
    }
    g->arc_written = ohacp_dev_arc_seg_state(g);
    return 1;
}

/* Adds (or, same number, replaces) a segment read from flash in the recording's ring. */
static void ring_put(ohacp_dev_t *d, ohacp_dev_srec_t *e, const ohacp_dev_sseg_t *g)
{
    ohacp_dev_sseg_t *last =
        e->nsegs == 0u ? NULL : &e->segs[(e->seg_head + e->nsegs - 1u) % OHACP_DEV_SSEG_N];
    (void)d;
#if OHACP_CFG_TWS
    if (g->seg.reason == OHACP_SEGSTART_TWS_SWITCH || (g->ended && g->end_reason == OHACP_SEGEND_TWS_SWITCH)) {
        e->split = 1;
    }
#endif
    if (last != NULL && last->seg.number == g->seg.number) {
        *last = *g;
        return;
    }
    if (e->nsegs == OHACP_DEV_SSEG_N) {
        const ohacp_dev_sseg_t *old = &e->segs[e->seg_head];
        e->old_ms += ohacp_dev_store_seg_ms(old, old->end_seq[0]);
        e->seg_head = (uint8_t)((e->seg_head + 1u) % OHACP_DEV_SSEG_N);
        e->nsegs--;
    }
    e->segs[(e->seg_head + e->nsegs) % OHACP_DEV_SSEG_N] = *g;
    e->nsegs++;
    if ((uint16_t)(g->seg.number + 1u) > e->nsegs_total) {
        e->nsegs_total = (uint16_t)(g->seg.number + 1u);
    }
}

static void note_end(ohacp_dev_srec_t *e, uint8_t t, uint32_t end)
{
    if (t < OHACP_DEV_TRACKS && end > e->end_seq[t]) {
        e->end_seq[t] = end;
    }
}

/* Rebuilds one table entry from a flash recording; 0 if it has no readable META. */
int ohacp_dev_archive_rebuild(ohacp_dev_t *d, ohacp_dev_srec_t *e, uint32_t arc_id)
{
    uint8_t buf[OHACP_CFG_ENC_FRAME_MAX > OHACP_DEV_ARC_SEG_LEN ? OHACP_CFG_ENC_FRAME_MAX
                                                                 : OHACP_DEV_ARC_SEG_LEN];
    ohacp_archive_cursor_t cur;
    ohacp_dev_sseg_t g;
    ohacp_arec_t rec;
    ohacp_dev_sseg_t *last;
    if (ohacp_archive_seek(&d->rec.arc, arc_id, &cur) != 0 ||
        ohacp_archive_next(&d->rec.arc, &cur, &rec, buf, sizeof buf) <= 0 ||
        rec.type != OHACP_AREC_META || rec.len != 9u + 1u + 2u * TAGS) {
        return 0;
    }
    memset(e, 0, sizeof *e);
    e->used = 1;
    e->retention = OHACP_RETAIN_ARCHIVE;
    e->arc = OHACP_DEV_ARC_ON | OHACP_DEV_ARC_STOP;
    e->arc_id = arc_id;
    e->id = ohacp_get_u32(buf);
    e->start_utc_s = ohacp_get_u32(buf + 4);
    e->layout = buf[8];
    e->access = get_access(d, buf + 9);
    while (ohacp_archive_next(&d->rec.arc, &cur, &rec, buf, sizeof buf) > 0) {
        if (rec.type == OHACP_AREC_FRAME) {
            note_end(e, rec.track, rec.seq + 1u);
        } else if (rec.type == OHACP_AREC_GAP && rec.len == 2u) {
            note_end(e, rec.track, rec.seq + ohacp_get_u16(buf));
        } else if (rec.type == OHACP_AREC_ACCESS && rec.len == 1u + 2u * TAGS) {
            e->access = get_access(d, buf);
        } else if (rec.type == OHACP_AREC_START && rec.len == 4u) {
            e->start_utc_s = ohacp_get_u32(buf);
#if OHACP_CFG_CALL_NUMBER
        } else if (rec.type == OHACP_AREC_NUMBER) {
            ohacp_dev_number_get(&e->number, buf, (size_t)rec.len);
#endif
        } else if (ohacp_dev_arc_seg_get(&rec, buf, &g)) {
            ring_put(d, e, &g);
        }
    }
    last = e->nsegs == 0u ? NULL : &e->segs[(e->seg_head + e->nsegs - 1u) % OHACP_DEV_SSEG_N];
    if (last != NULL && !last->ended) { /* cut by a power loss: ends at its last stored frame */
        uint8_t t;
        last->ended = 1;
        last->end_reason = OHACP_SEGEND_POWER;
        for (t = 0; t < OHACP_DEV_TRACKS; t++) {
            last->end_seq[t] = e->end_seq[t] > last->seg.first_seq[t] ? e->end_seq[t]
                                                                      : last->seg.first_seq[t];
        }
    }
    if (e->access == 0u) {
        e->arc |= OHACP_DEV_ARC_DEL; /* nobody may read it any more (spec 6.9) */
    }
    return 1;
}

void ohacp_dev_archive_mount(ohacp_dev_t *d)
{
    ohacp_archive_port_t port;
    ohacp_archive_geom_t geom;
    uint32_t ids[OHACP_CFG_ARCHIVE_RECORDINGS + OHACP_DEV_SREC_N];
    uint16_t n, i;
    uint8_t slot = 0;
    ohacp_dev_rec_t *r = &d->rec;
    r->arc_ready = 0;
    if (d->port.flash_read == NULL || d->port.flash_prog == NULL || d->port.flash_erase == NULL ||
        d->cfg.flash_sectors == 0u) {
        return;
    }
    port.read = d->port.flash_read;
    port.prog = d->port.flash_prog;
    port.erase = d->port.flash_erase;
    port.user = d->port.user;
    geom.sector_count = d->cfg.flash_sectors;
    geom.sector_size = d->cfg.flash_sector_size;
    geom.prog_unit = d->cfg.flash_prog_unit;
    if (geom.sector_size < 2u * OHACP_ARCH_SECTOR_HDR + OHACP_CFG_ENC_FRAME_MAX + 16u ||
        ohacp_archive_mount(&r->arc, &port, &geom) != 0) {
        return; /* unusable area: no ARCHIVE, OFFLINE is not announced */
    }
    r->arc_ready = 1;
    n = ohacp_archive_list(&r->arc, ids, (uint16_t)(sizeof ids / sizeof ids[0]));
    for (i = 0; i < n && slot < OHACP_DEV_SREC_N; i++) {
        /* rebuilt in a table entry, then moved to the compact index (stays if that is full) */
        if (ohacp_dev_archive_rebuild(d, &r->srec[slot], ids[i]) && !ohacp_dev_idx_demote(d, slot)) {
            slot++;
        }
    }
}

int ohacp_dev_archive_ready(const ohacp_dev_t *d)
{
    return d->rec.arc_ready;
}

#else

void ohacp_dev_archive_mount(ohacp_dev_t *d)
{
    (void)d;
}

int ohacp_dev_archive_ready(const ohacp_dev_t *d)
{
    (void)d;
    return 0;
}

#endif /* OHACP_DEV_ARCHIVE */
