/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * ohacp_archive functional tests against a RAM NOR simulator: basic round-trip, delete and
 * orphan sweep, storage-full, and multi-recording ordering. Power-cut tests are in
 * test_archive_power.c.
 */
#include "ohacp/ohacp_archive.h"
#include "ohacp_test.h"
#include "test_archive_nor.h"

test_archive_nor_t g_nor;

static void test_basic_roundtrip(void)
{
    ohacp_archive_t a;
    uint32_t id, listed[4];
    ohacp_archive_cursor_t cur;
    ohacp_arec_t rec;
    uint8_t payload[16];

    test_archive_reset_nor();
    id = test_archive_write_small_recording(&a, 0x11u);
    CHECK(id != 0u);
    CHECK(ohacp_archive_list(&a, listed, 4u) == 1u && listed[0] == id);

    CHECK(ohacp_archive_seek(&a, id, &cur) == 0);
    CHECK(ohacp_archive_next(&a, &cur, &rec, payload, sizeof payload) == 1);
    CHECK(rec.type == OHACP_AREC_META && rec.len == 4u && payload[0] == 0x11u);
    CHECK(ohacp_archive_next(&a, &cur, &rec, payload, sizeof payload) == 1);
    CHECK(rec.type == OHACP_AREC_FRAME && rec.len == 8u && payload[0] == 0x11u);
    CHECK(ohacp_archive_next(&a, &cur, &rec, payload, sizeof payload) == 1);
    CHECK(rec.type == OHACP_AREC_STOP);
    CHECK(ohacp_archive_next(&a, &cur, &rec, payload, sizeof payload) == 0);

    /* Remount over the same image: everything reads back the same. */
    {
        ohacp_archive_t b;
        ohacp_archive_port_t p = test_archive_port();
        ohacp_archive_geom_t gm = test_archive_geom();
        CHECK(ohacp_archive_mount(&b, &p, &gm) == 0);
        CHECK(ohacp_archive_list(&b, listed, 4u) == 1u && listed[0] == id);
        /* The small recording (META+FRAME+STOP) fits in its single allocated sector. */
        CHECK(ohacp_archive_free_bytes(&b) ==
              ohacp_archive_capacity(&b) - TEST_ARCHIVE_SECTOR_SIZE);
    }
}

static void test_delete_and_sweep(void)
{
    ohacp_archive_t a;
    uint32_t id, listed[4];
    uint32_t free_before;

    test_archive_reset_nor();
    id = test_archive_write_small_recording(&a, 0x22u);
    CHECK(id != 0u);
    free_before = ohacp_archive_free_bytes(&a);
    CHECK(ohacp_archive_delete(&a, id) == 0);
    CHECK(ohacp_archive_list(&a, listed, 4u) == 0u);
    /* The META sector is reclaimed immediately; a second one may still be orphaned. */
    CHECK(ohacp_archive_free_bytes(&a) >= free_before + TEST_ARCHIVE_SECTOR_SIZE);
    while (ohacp_archive_sweep_orphans(&a) == 1) {
    }
    CHECK(ohacp_archive_free_bytes(&a) == ohacp_archive_capacity(&a));

    /* Remounting after delete must not resurrect the recording. */
    {
        ohacp_archive_t b;
        ohacp_archive_port_t p = test_archive_port();
        ohacp_archive_geom_t gm = test_archive_geom();
        CHECK(ohacp_archive_mount(&b, &p, &gm) == 0);
        CHECK(ohacp_archive_list(&b, listed, 4u) == 0u);
    }
}

static void test_storage_full(void)
{
    ohacp_archive_t a;
    ohacp_archive_port_t p = test_archive_port();
    ohacp_archive_geom_t gm = test_archive_geom();
    uint32_t id;
    ohacp_arec_t rec;
    uint8_t meta[4] = {0};
    uint8_t frame[8] = {0};
    int rc, full_seen = 0;
    int i;

    test_archive_reset_nor();
    CHECK(ohacp_archive_mount(&a, &p, &gm) == 0);
    id = ohacp_archive_begin(&a, meta, sizeof meta);
    CHECK(id != 0u);
    rec.type = OHACP_AREC_FRAME;
    rec.track = 0u;
    rec.aux = 0u;
    rec.len = sizeof frame;
    rec.seq = 0u;
    /* Keep appending until the 6 data sectors (8 total - 2 superblock) are exhausted. */
    for (i = 0; i < 4000; i++) {
        rec.seq = (uint32_t)i;
        rc = ohacp_archive_append(&a, id, &rec, frame);
        if (rc == OHACP_ARCHIVE_FULL) {
            full_seen = 1;
            break;
        }
        CHECK(rc == 0);
    }
    CHECK(full_seen == 1);
    CHECK(ohacp_archive_free_bytes(&a) == 0u);
}

static void test_two_recordings_and_access_order(void)
{
    ohacp_archive_t a;
    ohacp_archive_port_t p = test_archive_port();
    ohacp_archive_geom_t gm = test_archive_geom();
    uint32_t id1, id2, listed[4];
    uint8_t meta[2] = {1, 2};

    test_archive_reset_nor();
    CHECK(ohacp_archive_mount(&a, &p, &gm) == 0);
    id1 = ohacp_archive_begin(&a, meta, sizeof meta);
    id2 = ohacp_archive_begin(&a, meta, sizeof meta);
    CHECK(id1 != 0u && id2 != 0u && id1 != id2);
    CHECK(ohacp_archive_list(&a, listed, 4u) == 2u);

    CHECK(ohacp_archive_delete(&a, id1) == 0);
    CHECK(ohacp_archive_list(&a, listed, 4u) == 1u && listed[0] == id2);

    /* A fresh recording after a delete must not reuse the deleted id. */
    {
        uint32_t id3 = ohacp_archive_begin(&a, meta, sizeof meta);
        CHECK(id3 != 0u && id3 != id1 && id3 != id2);
    }
}

int main(void)
{
    test_basic_roundtrip();
    test_delete_and_sweep();
    test_storage_full();
    test_two_recordings_and_access_order();
    return ohacp_test_report("archive");
}
