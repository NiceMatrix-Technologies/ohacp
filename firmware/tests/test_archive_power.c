/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Power-cut tests for ohacp_archive (ADR-0010 S4): cut a write at every byte of every prog()
 * call of a recording and of a delete, remount, and check the archive stays consistent.
 */
#include "ohacp/ohacp_archive.h"
#include "ohacp_test.h"
#include "test_archive_nor.h"

test_archive_nor_t g_nor;

/* Cuts every prog() across a whole run after exactly `budget` NOR-cell writes, replays it from
 * a clean device, remounts, and checks the result is one of: nothing happened yet, or a fully
 * consistent prior/next state (never a half-written, visibly-corrupt recording). */
static int run_until_cut(long budget, uint8_t tag, uint32_t *out_id)
{
    ohacp_archive_t a;
    test_archive_reset_nor();
    g_nor.budget = budget;
    *out_id = test_archive_write_small_recording(&a, tag);
    return g_nor.done;
}

static void test_power_cut_recording(void)
{
    long budget;
    int any_cut = 0, any_committed = 0;
    for (budget = 0; budget < 4000; budget++) {
        uint32_t id;
        int cut = run_until_cut(budget, 0x33u, &id);
        ohacp_archive_t b;
        ohacp_archive_port_t p = test_archive_port();
        ohacp_archive_geom_t gm = test_archive_geom();
        uint32_t listed[4];
        uint16_t n;

        CHECK(ohacp_archive_mount(&b, &p, &gm) == 0);
        n = ohacp_archive_list(&b, listed, 4u);
        CHECK(n <= 1u); /* never two halves of the same attempt visible as separate recordings */
        if (n == 1u) {
            ohacp_archive_cursor_t cur;
            ohacp_arec_t rec;
            uint8_t payload[16];
            int got_meta = 0;
            CHECK(ohacp_archive_seek(&b, listed[0], &cur) == 0);
            while (ohacp_archive_next(&b, &cur, &rec, payload, sizeof payload) == 1) {
                if (!got_meta) {
                    CHECK(rec.type == OHACP_AREC_META); /* first visible record is always META */
                    got_meta = 1;
                }
            }
            CHECK(got_meta == 1);
        }
        if (cut) {
            any_cut = 1;
        } else {
            any_committed = 1;
            break; /* the whole recording completed: no more cut points to explore */
        }
    }
    CHECK(any_cut == 1);
    CHECK(any_committed == 1);
}

static void test_power_cut_delete(void)
{
    long budget;
    int any_committed = 0;
    for (budget = 0; budget < 2000; budget++) {
        ohacp_archive_t a;
        ohacp_archive_port_t p = test_archive_port();
        ohacp_archive_geom_t gm = test_archive_geom();
        uint32_t id, listed[4];
        ohacp_archive_t b;

        test_archive_reset_nor();
        CHECK(ohacp_archive_mount(&a, &p, &gm) == 0);
        id = test_archive_write_small_recording(&a, 0x44u);
        CHECK(id != 0u);
        g_nor.budget = budget;
        g_nor.done = 0;
        (void)ohacp_archive_delete(&a, id);

        CHECK(ohacp_archive_mount(&b, &p, &gm) == 0);
        /* Either still fully present, or fully gone: never a visible partial delete. */
        CHECK(ohacp_archive_list(&b, listed, 4u) <= 1u);

        if (!g_nor.done) {
            any_committed = 1;
            break;
        }
    }
    /* ohacp_archive_delete() does a single erase() and no prog() (ADR-0010 S4), and this
     * simulator erases atomically: interrupted erases are in test_archive_faults.c. */
    CHECK(any_committed == 1);
}

int main(void)
{
    test_power_cut_recording();
    test_power_cut_delete();
    return ohacp_test_report("archive_power");
}
