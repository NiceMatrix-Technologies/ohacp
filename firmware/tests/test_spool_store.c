/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* RAM retention store (storage/ohacp_spool.c): records, gap merging, release, eviction policy. */
#include <string.h>

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_spool.h"
#include "ohacp_test.h"

static uint8_t buf[200];
static ohacp_spool_t sp;

/* Record covering seq of (slot, track), or 0. */
static int find(uint8_t slot, uint8_t track, uint32_t seq, ohacp_srec_t *out)
{
    uint32_t pos = sp.base;
    uint16_t n;
    while ((n = ohacp_spool_read(&sp, pos, out)) > 0u) {
        uint32_t cnt = out->type == OHACP_SREC_GAP ? out->len : 1u;
        if (out->type != OHACP_SREC_TOMB && out->slot == slot && out->track == track &&
            out->seq <= seq && seq < out->seq + cnt) {
            return 1;
        }
        pos += n;
    }
    return 0;
}

static void test_records(void)
{
    uint8_t f[20], g[20];
    ohacp_srec_t r;
    uint32_t pos;
    memset(f, 0xAB, sizeof f);
    ohacp_spool_init(&sp, buf, sizeof buf);
    CHECK(ohacp_spool_put_frame(&sp, 1, 0, 0, 0, f, 20, &pos) && pos == 0u);
    CHECK(ohacp_spool_put_gap(&sp, 1, 0, 1, 3, OHACP_GAP_SOURCE_LOSS) == 3u);
    CHECK(ohacp_spool_put_gap(&sp, 1, 0, 4, 2, OHACP_GAP_SOURCE_LOSS) == 2u); /* merged */
    CHECK(ohacp_spool_put_gap(&sp, 1, 1, 0, 1, OHACP_GAP_SOURCE_LOSS) == 1u); /* other track */
    CHECK(sp.ring.used == 28u + 8u + 8u && sp.bytes[1] == 44u);
    CHECK(find(1, 0, 5, &r) && r.type == OHACP_SREC_GAP && r.seq == 1u && r.len == 5u);
    CHECK(find(1, 0, 0, &r) && r.type == OHACP_SREC_FRAME && r.len == 20u);
    ohacp_spool_payload(&sp, &r, g);
    CHECK(memcmp(f, g, 20) == 0);
    CHECK(!find(0, 0, 0, &r));
    /* acknowledged head of a gap shortens it; the frame is released */
    ohacp_spool_release(&sp, 1, 0, 0, 3);
    CHECK(!find(1, 0, 0, &r) && !find(1, 0, 2, &r));
    CHECK(find(1, 0, 3, &r) && r.seq == 3u && r.len == 3u);
    CHECK(sp.ring.used == 16u); /* released frame at the head was freed */
    ohacp_spool_release_slot(&sp, 1);
    CHECK(sp.ring.used == 0u && sp.bytes[1] == 0u);
}

static void test_eviction(void)
{
    uint8_t f[40];
    ohacp_srec_t r;
    uint32_t seq;
    memset(f, 1, sizeof f);
    ohacp_spool_init(&sp, buf, sizeof buf); /* 200 bytes: four 48-byte frame records */
    for (seq = 0; seq < 4u; seq++) {
        CHECK(ohacp_spool_put_frame(&sp, 0, 0, seq, 0, f, 40, NULL));
    }
    /* undelivered audio is never overwritten */
    CHECK(!ohacp_spool_put_frame(&sp, 0, 0, 4, 0, f, 40, NULL));
    CHECK(sp.evicted == 0u);
    /* a delivered frame at the head gives way */
    CHECK(find(0, 0, 0, &r));
    ohacp_spool_set_aux(&sp, &r, OHACP_SREC_SENT);
    CHECK(ohacp_spool_put_frame(&sp, 0, 0, 4, 0, f, 40, NULL));
    CHECK(sp.evicted == 1u && !find(0, 0, 0, &r) && find(0, 0, 4, &r));
    /* a delivered frame behind an undelivered one waits for its turn */
    CHECK(find(0, 0, 2, &r));
    ohacp_spool_set_aux(&sp, &r, OHACP_SREC_SENT);
    CHECK(!ohacp_spool_put_frame(&sp, 0, 0, 5, 0, f, 40, NULL));
    /* released records are freed first */
    ohacp_spool_release(&sp, 0, 0, 1, 2);
    CHECK(ohacp_spool_put_gap(&sp, 0, 0, 5, 1, OHACP_GAP_OVERFLOW) == 1u);
    CHECK(sp.base > 0u && find(0, 0, 5, &r) && r.type == OHACP_SREC_GAP);
    CHECK(ohacp_spool_level(&sp) > 50u);
}

int main(void)
{
    test_records();
    test_eviction();
    return ohacp_test_report("spool_store");
}
