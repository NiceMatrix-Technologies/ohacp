/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Flash that misbehaves (ADR-0010 S4): sectors filled to the last byte, damaged records, erases
 * and superblock writes cut by a power loss, worn sectors, failing reads. The rule checked
 * everywhere: what ohacp_archive_append() accepted can be read back, and one bad spot costs at
 * most what is stored there.
 */
#include <string.h>

#include "ohacp/ohacp_archive.h"
#include "ohacp_test.h"

#define SECTORS 12u
#define SS_MAX  4096u
#define META    26u

/* A NOR chip: programming only clears bits and never reports cells that were not erased. */
static uint8_t mem[SECTORS * SS_MAX];
static uint32_t ss = 256u;
static uint8_t unit = 4u;
static uint16_t stuck_prog, stuck_erase; /* sector that ignores programming / erasing (0: none) */
static uint32_t read_fail_at;            /* reads touching this address fail (0: none) */
static unsigned read_fail_n;             /* ... that many times (~0u: always) */
static long budget;                      /* bytes programmed before a power cut (-1: no cut) */
static unsigned erases[SECTORS];

static int rd(void *u, uint32_t addr, uint8_t *b, uint16_t n)
{
    (void)u;
    CHECK(addr + n <= SECTORS * ss && addr / ss == (addr + n - 1u) / ss);
    if (read_fail_at != 0u && read_fail_n > 0u && addr <= read_fail_at && read_fail_at < addr + n) {
        read_fail_n -= read_fail_n != ~0u;
        return -1;
    }
    memcpy(b, mem + addr, n);
    return 0;
}

static int pr(void *u, uint32_t addr, const uint8_t *data, uint16_t n)
{
    uint16_t i;
    (void)u;
    CHECK(addr % unit == 0u && n % unit == 0u && n <= OHACP_CFG_ARCHIVE_PROG_MAX);
    for (i = 0; i < n && budget != 0; i++) {
        if (stuck_prog == 0u || addr / ss != stuck_prog) {
            mem[addr + i] &= data[i];
        }
        budget -= budget > 0;
    }
    return budget == 0 ? -1 : 0;
}

static int er(void *u, uint16_t sector)
{
    (void)u;
    erases[sector]++;
    if (stuck_erase == 0u || sector != stuck_erase) {
        memset(mem + sector * ss, 0xFF, ss);
    }
    return 0; /* a worn sector does not report it either */
}

static void mount(ohacp_archive_t *a)
{
    ohacp_archive_port_t p = {rd, pr, er, NULL};
    ohacp_archive_geom_t g;
    g.sector_count = SECTORS;
    g.sector_size = ss;
    g.prog_unit = unit;
    CHECK(ohacp_archive_mount(a, &p, &g) == 0);
}

static void fresh(ohacp_archive_t *a, uint32_t sector_size, uint8_t prog_unit)
{
    ss = sector_size;
    unit = prog_unit;
    stuck_prog = stuck_erase = 0u;
    read_fail_at = 0u;
    read_fail_n = 0u;
    budget = -1;
    memset(erases, 0, sizeof erases);
    memset(mem, 0xFF, sizeof mem);
    mount(a);
}

static uint32_t begin(ohacp_archive_t *a)
{
    uint8_t m[META];
    memset(m, 0x4Du, sizeof m);
    return ohacp_archive_begin(a, m, sizeof m);
}

/* Appends frames first..first+n-1 of len bytes (content from the number); returns how many the
 * archive accepted. */
static unsigned put(ohacp_archive_t *a, uint32_t id, uint32_t first, unsigned n, uint32_t len)
{
    uint8_t f[400];
    ohacp_arec_t r;
    unsigned i, ok = 0;
    for (i = 0; i < n; i++) {
        memset(&r, 0, sizeof r);
        memset(f, (int)(first + i), sizeof f);
        r.type = OHACP_AREC_FRAME;
        r.len = len;
        r.seq = first + i;
        ok += ohacp_archive_append(a, id, &r, f) == 0;
    }
    return ok;
}

static uint32_t last_seq;

/* Counts readable frames; each must hold its own content, in order. */
static unsigned get(ohacp_archive_t *a, uint32_t id)
{
    uint8_t f[400];
    ohacp_archive_cursor_t c;
    ohacp_arec_t r;
    unsigned n = 0;
    int rc;
    last_seq = 0u;
    if (ohacp_archive_seek(a, id, &c) != 0) {
        return 0u;
    }
    while ((rc = ohacp_archive_next(a, &c, &r, f, sizeof f)) == 1) {
        if (r.type == OHACP_AREC_FRAME) {
            CHECK(n == 0u || r.seq > last_seq);
            CHECK(r.len == 0u || (f[0] == (uint8_t)r.seq && f[r.len - 1u] == (uint8_t)r.seq));
            last_seq = r.seq;
            n++;
        }
    }
    CHECK(rc == 0);
    return n;
}

static uint32_t only(ohacp_archive_t *a)
{
    uint32_t ids[4];
    CHECK(ohacp_archive_list(a, ids, 4u) == 1u);
    return ids[0];
}

/* Every frame size with every programming unit: records end anywhere in a sector, also at its
 * last byte or with less than a record header left. */
static void test_every_size(void)
{
    static const uint8_t units[] = {1u, 2u, 4u, 8u, 16u};
    static ohacp_archive_t a;
    uint32_t len, id;
    unsigned u, n;
    for (u = 0; u < sizeof units; u++) {
        for (len = 0u; len <= 324u; len++) {
            fresh(&a, 1024u, units[u]);
            id = begin(&a);
            n = put(&a, id, 0u, 16u, len);
            CHECK(n == 16u && get(&a, id) == n);
            mount(&a); /* also when continued after a reboot */
            CHECK(put(&a, only(&a), n, 3u, len) == 3u && get(&a, id) == n + 3u);
        }
    }
}

/* One flipped bit anywhere in the third data sector: at most the rest of that sector is lost,
 * and only the record itself when its mark (byte 0) and length (bytes 4-7) are intact. */
static void test_damaged_record(void)
{
    static ohacp_archive_t a;
    uint32_t id, off;
    unsigned n, per_sector = (256u - 16u) / 56u;
    for (off = 16u; off < 16u + per_sector * 56u; off++) {
        uint32_t in_rec = (off - 16u) % 56u;
        fresh(&a, 256u, 4u);
        id = begin(&a);
        CHECK(put(&a, id, 0u, 24u, 40u) == 24u);
        mem[4u * ss + off] ^= 0x10u;
        n = get(&a, id);
        CHECK(n >= 24u - per_sector && last_seq == 23u);
        CHECK(in_rec == 0u || (in_rec >= 4u && in_rec < 8u) || n >= 23u);
        mount(&a);
        CHECK(get(&a, id) == n && put(&a, id, 24u, 2u, 40u) == 2u && get(&a, id) == n + 2u);
    }
}

/* Power fails at every byte of a write; what is appended after the reboot is readable. */
static void test_append_after_cut(void)
{
    static ohacp_archive_t a;
    uint32_t id;
    long cut;
    for (cut = 1; cut < 56; cut++) {
        fresh(&a, 256u, 1u);
        id = begin(&a);
        CHECK(put(&a, id, 0u, 2u, 40u) == 2u);
        budget = cut;
        CHECK(put(&a, id, 2u, 1u, 40u) == 0u);
        budget = -1;
        mount(&a);
        CHECK(only(&a) == id && put(&a, id, 3u, 2u, 40u) == 2u && get(&a, id) == 4u);
    }
}

/* Power fails during an erase: any part of the sector can be erased, the rest still holds data. */
static void test_cut_erase(void)
{
    static ohacp_archive_t a;
    uint32_t id, k, s;
    int head;
    for (head = 0; head < 2; head++) {
        for (k = 1u; k < 256u; k += 5u) {
            fresh(&a, 256u, 4u);
            id = begin(&a);
            CHECK(put(&a, id, 0u, 30u, 40u) == 30u);
            for (s = 2u; s < SECTORS; s++) { /* the first or the last k bytes are erased */
                memset(mem + s * ss + (head ? 0u : ss - k), 0xFF, k);
            }
            mem[2u * ss] = 0xFFu; /* the META sector lost its header in any case */
            mount(&a);
            id = begin(&a); /* in a call: no idle time before it */
            if (id == 0u) { /* every sector needs the interrupted erase again first */
                while (ohacp_archive_sweep_orphans(&a) == 1) {
                }
                id = begin(&a);
            }
            CHECK(id != 0u);
            s = put(&a, id, 0u, 20u, 40u);
            CHECK(s > 0u && get(&a, id) == s);
            while (ohacp_archive_sweep_orphans(&a) == 1) {
            }
            CHECK(ohacp_archive_free_bytes(&a) + ohacp_archive_bytes_of(&a, id) ==
                  ohacp_archive_capacity(&a));
            CHECK(put(&a, id, 20u, 4u, 40u) == 4u && get(&a, id) == s + 4u);
        }
    }
}

/* A sector that ignores programming or erasing is worked around, without endless erasing. */
static void test_worn_sector(void)
{
    static ohacp_archive_t a;
    uint32_t id;
    uint16_t s;
    unsigned i;
    for (s = 2u; s < 8u; s++) { /* s == 2: the META sector */
        fresh(&a, 256u, 4u);
        stuck_prog = s;
        id = begin(&a);
        CHECK(id != 0u && put(&a, id, 0u, 24u, 40u) == 24u && get(&a, id) == 24u);
        mount(&a);
        CHECK(only(&a) == id && get(&a, id) == 24u);

        fresh(&a, 256u, 4u);
        id = begin(&a);
        CHECK(put(&a, id, 0u, 24u, 40u) == 24u);
        stuck_erase = s;
        CHECK(ohacp_archive_delete(&a, id) == 0);
        for (i = 0; i < 100u; i++) {
            (void)ohacp_archive_sweep_orphans(&a);
        }
        CHECK(erases[s] <= 4u && !ohacp_archive_has_orphans(&a));
        CHECK(ohacp_archive_free_bytes(&a) == ohacp_archive_capacity(&a) - ss);
        mount(&a); /* the deleted recording does not come back */
        CHECK(ohacp_archive_list(&a, &id, 1u) == 0u);
        id = begin(&a);
        CHECK(put(&a, id, 0u, 24u, 40u) == 24u && get(&a, id) == 24u);
    }
}

/* Reads that fail now and then lose nothing; data that cannot be read at mount is not erased. */
static void test_failing_reads(void)
{
    static ohacp_archive_t a;
    uint32_t id;
    fresh(&a, 256u, 4u);
    id = begin(&a);
    CHECK(put(&a, id, 0u, 24u, 40u) == 24u);
    read_fail_at = 4u * ss + 20u;
    read_fail_n = 2u;
    CHECK(get(&a, id) == 24u);
    read_fail_n = ~0u; /* a record that stays unreadable: its sector at most */
    CHECK(get(&a, id) >= 20u && last_seq == 23u);
    read_fail_at = 4u * ss;
    mount(&a);
    CHECK(ohacp_archive_sweep_orphans(&a) == 1 && erases[4] == 0u);
    while (ohacp_archive_sweep_orphans(&a) == 1) {
    }
    CHECK(erases[4] == 0u);
    read_fail_n = 0u;
    mount(&a);
    CHECK(get(&a, id) == 24u);
}

/* Power fails while a superblock entry is written: later updates still survive a reboot, also
 * across the switch between the two superblock sectors. */
static void test_superblock_cut(void)
{
    static ohacp_archive_t a;
    uint32_t want;
    unsigned before, i;
    long cut;
    for (before = 0; before < 30u; before++) {
        for (cut = 1; cut < 20; cut++) {
            fresh(&a, 256u, 4u);
            for (i = 0; i < before; i++) {
                ohacp_archive_note_lost(&a);
                CHECK(ohacp_archive_sb_sync(&a) == 0);
            }
            ohacp_archive_note_lost(&a);
            budget = cut;
            (void)ohacp_archive_sb_sync(&a);
            budget = -1;
            mount(&a);
            want = a.lost;
            CHECK(want == before || want == before + 1u);
            for (i = 0; i < 3u; i++) {
                ohacp_archive_note_lost(&a);
                CHECK(ohacp_archive_sb_sync(&a) == 0);
            }
            mount(&a);
            CHECK(a.lost == want + 3u);
        }
    }
}

/* One short recording per boot, always deleted: the erases spread over all data sectors. */
static void test_wear_across_reboots(void)
{
    static ohacp_archive_t a;
    unsigned i, lo = ~0u, hi = 0u;
    uint32_t id;
    fresh(&a, 256u, 4u);
    for (i = 0; i < 200u; i++) {
        mount(&a);
        id = begin(&a);
        CHECK(put(&a, id, 0u, 2u, 40u) == 2u);
        CHECK(ohacp_archive_delete(&a, id) == 0 && ohacp_archive_sb_sync(&a) == 0);
    }
    for (i = 2u; i < SECTORS; i++) {
        lo = erases[i] < lo ? erases[i] : lo;
        hi = erases[i] > hi ? erases[i] : hi;
    }
    CHECK(lo == 20u && hi == 20u);
}

int main(void)
{
    test_every_size();
    test_damaged_record();
    test_append_after_cut();
    test_cut_erase();
    test_worn_sector();
    test_failing_reads();
    test_superblock_cut();
    test_wear_across_reboots();
    return ohacp_test_report("archive_faults");
}
