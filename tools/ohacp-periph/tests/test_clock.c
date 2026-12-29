/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Date of recordings (spec 5.9): an earphone learns the time from a client. What it recorded before
 * gets its date then, wherever it is kept (being recorded, RAM, flash, compact index, after a
 * restart); a recording that waited for a call starts with the call.
 */
#include <string.h>

#include "ohacp/ohacp_registry.h"
#include "ohacp_test.h"
#include "rig.h"

#define UTC 1798300000u /* 2026-12-26 */

/* LIST_RECORDINGS: start of a recording, or 0xFFFFFFFF if it is not listed. */
static uint32_t start_of(uint32_t id)
{
    const ohacp_dev_rec_t *r = &rig_dev(0)->rec;
    uint16_t i;
    for (i = 0; i < OHACP_DEV_SREC_N; i++) {
        if (r->srec[i].used && r->srec[i].id == id) {
            return ohacp_dev_clock_start(&r->srec[i]);
        }
    }
    for (i = 0; i < OHACP_CFG_ARCHIVE_RECORDINGS; i++) {
        ohacp_rec_entry_t e;
        if (r->aidx[i].arc_id != 0u && r->aidx[i].id == id) {
            ohacp_dev_idx_entry(rig_dev(0), &r->aidx[i], &e);
            return e.start_utc_s;
        }
    }
    return 0xFFFFFFFFu;
}

/* The clock of a client, UTC at rig time 0 of this test. */
static uint32_t zero;
static void sync(void)
{
    ohacp_dev_set_utc(rig_dev(0), ((uint64_t)UTC + (rig_now - zero) / 1000u) * 1000u);
}

static int near(uint32_t got, uint32_t rig_ms)
{
    uint32_t want = UTC + (rig_ms - zero) / 1000u;
    return got + 2u >= want && got <= want + 2u;
}

static uint32_t call(uint8_t retention, uint32_t ms, uint32_t *began)
{
    uint32_t id;
    rig_record(retention);
    id = rig_dev(0)->rec.id;
    rig_run(7000); /* waits for the call */
    rig_cmd("call in");
    rig_run(1000);
    rig_cmd("answer");
    *began = rig_now;
    rig_run(ms);
    rig_cmd("hangup");
    rig_stop();
    return id;
}

static void test_ram(void)
{
    uint32_t id, began;
    rig_setup(0);
    zero = rig_now;
    id = call(OHACP_RETAIN_SPOOL, 1500, &began);
    CHECK(start_of(id) == 0u); /* the earphone does not know the time */
    rig_run(20000);
    sync();
    CHECK(near(start_of(id), began));
    sync(); /* again: nothing changes */
    CHECK(near(start_of(id), began));
    id = call(OHACP_RETAIN_SPOOL, 1500, &began);
    CHECK(near(start_of(id), began));
}

/* More recordings than the table holds, synchronised late, then a restart. */
static void test_flash(int busy)
{
    uint32_t id[OHACP_DEV_SREC_N + 3u], began[OHACP_DEV_SREC_N + 3u];
    unsigned i, n = OHACP_DEV_SREC_N + 3u;
    rig_setup(1024);
    zero = rig_now;
    for (i = 0; i < n; i++) {
        id[i] = call(OHACP_RETAIN_ARCHIVE, 1500, &began[i]);
        CHECK(start_of(id[i]) == 0u);
    }
    if (busy) { /* the time arrives during the next recording */
        rig_record(OHACP_RETAIN_ARCHIVE);
        rig_cmd("call in");
        rig_cmd("answer");
        rig_run(1000);
    }
    sync();
    for (i = 0; i < n; i++) {
        CHECK(near(start_of(id[i]), began[i]));
    }
    rig_run(2000);
    if (busy) {
        CHECK(near(start_of(rig_dev(0)->rec.id), rig_now - 3000u));
        rig_cmd("hangup");
        rig_stop();
    }
    rig_run(2000);
    rig_restart();
    CHECK(!rig_dev(0)->utc_valid);
    for (i = 0; i < n; i++) {
        CHECK(near(start_of(id[i]), began[i])); /* read back from flash */
    }
}

/* A restart before the time was known: the date stays unknown and is not made up. */
static void test_restart_first(void)
{
    uint32_t id, began;
    rig_setup(1024);
    zero = rig_now;
    id = call(OHACP_RETAIN_ARCHIVE, 1500, &began);
    rig_run(1000);
    rig_restart();
    sync();
    CHECK(start_of(id) == 0u);
}

int main(void)
{
    test_ram();
    test_flash(0);
    test_flash(1);
    test_restart_first();
    periph_pair_close(&rig_pair);
    return ohacp_test_report("periph_clock");
}
