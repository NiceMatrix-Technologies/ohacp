/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Link packet fragmentation and reassembly (spec 2.4), including spec vectors V1 and V6. */
#include <string.h>

#include "ohacp/ohacp_link.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp_test.h"

static void test_fragment_v1(void)
{
    uint8_t msg[64], pkt[20], want[20];
    size_t len = ohacp_test_hex("01 00 34 12 01 01 00 00 10 01 14 4e 69 63 65 52 65 63 6f 72 64"
                                " 65 72 2d 45 78 61 6d 70 6c 65",
                                msg, sizeof msg);
    ohacp_frag_t f;
    size_t n;
    ohacp_frag_init(&f, OHACP_CH_CONTROL, msg, len);
    n = ohacp_frag_next(&f, 5, pkt, 20);
    CHECK_MEM(pkt, n, want, ohacp_test_hex("85 01 00 34 12 01 01 00 00 10 01 14 4e 69 63 65 52 65 63 6f", want, sizeof want));
    n = ohacp_frag_next(&f, 5, pkt, 20);
    CHECK_MEM(pkt, n, want, ohacp_test_hex("45 72 64 65 72 2d 45 78 61 6d 70 6c 65", want, sizeof want));
    CHECK(ohacp_frag_next(&f, 5, pkt, 20) == 0);
}

static void test_reassemble_from_client(void)
{
    uint8_t b0[64], b1[64], msg[64];
    ohacp_reasm_slot_t slots[2];
    ohacp_reasm_t r;
    ohacp_msg_view_t v;
    size_t len = ohacp_test_hex("01 00 34 12 01 01 00 00 10 01 14 4e 69 63 65 52 65 63 6f 72 64"
                                " 65 72 2d 45 78 61 6d 70 6c 65",
                                msg, sizeof msg);
    uint8_t a1[20], a2[20], c1[20], c2[20];
    size_t na1, na2, nc1, nc2;
    ohacp_frag_t f;

    slots[0].buf = b0;
    slots[0].cap = sizeof b0;
    slots[1].buf = b1;
    slots[1].cap = sizeof b1;
    ohacp_reasm_init(&r, OHACP_REASM_FROM_CLIENT, slots, 2);

    /* Two apps (TAG 5 and 9) interleave their fragments: both messages survive. */
    ohacp_frag_init(&f, 0, msg, len);
    na1 = ohacp_frag_next(&f, 5, a1, 20);
    na2 = ohacp_frag_next(&f, 5, a2, 20);
    ohacp_frag_init(&f, 0, msg, len);
    nc1 = ohacp_frag_next(&f, 9, c1, 20);
    nc2 = ohacp_frag_next(&f, 9, c2, 20);
    CHECK(ohacp_reasm_push(&r, a1, na1, &v) == OHACP_REASM_PENDING);
    CHECK(ohacp_reasm_push(&r, c1, nc1, &v) == OHACP_REASM_PENDING);
    CHECK(ohacp_reasm_push(&r, a2, na2, &v) == OHACP_REASM_COMPLETE);
    CHECK(v.low4 == 5 && v.ch == 0 && v.dropped == 0);
    CHECK_MEM(v.data, v.len, msg, len);
    CHECK(ohacp_reasm_push(&r, c2, nc2, &v) == OHACP_REASM_COMPLETE);
    CHECK(v.low4 == 9);
    CHECK_MEM(v.data, v.len, msg, len);

    /* Continuation without a start is dropped. */
    CHECK(ohacp_reasm_push(&r, a2, na2, &v) == OHACP_REASM_DROPPED);

    /* A third sender evicts the oldest unfinished message. */
    CHECK(ohacp_reasm_push(&r, a1, na1, &v) == OHACP_REASM_PENDING);
    CHECK(ohacp_reasm_push(&r, c1, nc1, &v) == OHACP_REASM_PENDING);
    a1[0] = (uint8_t)((a1[0] & 0xF0u) | 3u);
    CHECK(ohacp_reasm_push(&r, a1, na1, &v) == OHACP_REASM_DROPPED);
    CHECK(ohacp_reasm_push(&r, a2, na2, &v) == OHACP_REASM_DROPPED); /* TAG 5 was evicted */
    CHECK(ohacp_reasm_push(&r, c2, nc2, &v) == OHACP_REASM_COMPLETE);

    /* A message larger than the slot is dropped. */
    slots[0].cap = 10;
    slots[1].cap = 10;
    ohacp_reasm_reset(&r);
    CHECK(ohacp_reasm_push(&r, c1, nc1, &v) == OHACP_REASM_DROPPED);
    CHECK(ohacp_reasm_push(&r, c2, nc2, &v) == OHACP_REASM_DROPPED);

    /* The same limit for a message in a single packet. */
    c1[0] = (uint8_t)(OHACP_LINK_S | OHACP_LINK_E | 0x5u);
    CHECK(ohacp_reasm_push(&r, c1, 12, &v) == OHACP_REASM_DROPPED);
    CHECK(ohacp_reasm_push(&r, c1, 11, &v) == OHACP_REASM_COMPLETE && v.len == 10);
}

static void test_reassemble_from_device(void)
{
    uint8_t b0[256], b1[256], msg[200], pkts[8][20];
    size_t lens[8], len, i, np = 0;
    ohacp_reasm_slot_t slots[2];
    ohacp_reasm_t r;
    ohacp_msg_view_t v;
    ohacp_frag_t f;

    for (len = 0; len < 117; len++) {
        msg[len] = (uint8_t)(len * 7u);
    }
    slots[0].buf = b0;
    slots[0].cap = sizeof b0;
    slots[1].buf = b1;
    slots[1].cap = sizeof b1;
    ohacp_reasm_init(&r, OHACP_REASM_FROM_DEVICE, slots, 2);
    ohacp_frag_init(&f, OHACP_CH_LIVE, msg, len);
    while ((lens[np] = ohacp_frag_next(&f, (uint8_t)((9u + np) & 0xFu), pkts[np], 20)) != 0u) {
        np++;
    }
    CHECK(np == 7); /* as in spec vector V6 at ATT MTU 23 */
    for (i = 0; i + 1 < np; i++) {
        CHECK(ohacp_reasm_push(&r, pkts[i], lens[i], &v) == OHACP_REASM_PENDING);
    }
    CHECK(ohacp_reasm_push(&r, pkts[np - 1], lens[np - 1], &v) == OHACP_REASM_COMPLETE);
    CHECK(v.ch == OHACP_CH_LIVE);
    CHECK_MEM(v.data, v.len, msg, len);

    /* A skipped LSEQ discards the unfinished message. */
    ohacp_reasm_reset(&r);
    CHECK(ohacp_reasm_push(&r, pkts[0], lens[0], &v) == OHACP_REASM_PENDING);
    CHECK(ohacp_reasm_push(&r, pkts[2], lens[2], &v) == OHACP_REASM_DROPPED);
    CHECK(ohacp_reasm_push(&r, pkts[3], lens[3], &v) == OHACP_REASM_DROPPED);

    /* Single-packet messages are delivered without copying. */
    ohacp_reasm_reset(&r);
    pkts[0][0] = (uint8_t)(OHACP_LINK_S | OHACP_LINK_E | 0x2u);
    CHECK(ohacp_reasm_push(&r, pkts[0], 20, &v) == OHACP_REASM_COMPLETE);
    CHECK(v.data == pkts[0] + 1 && v.len == 19);
    CHECK(ohacp_reasm_push(&r, pkts[0], 0, &v) == OHACP_REASM_DROPPED);
}

int main(void)
{
    test_fragment_v1();
    test_reassemble_from_client();
    test_reassemble_from_device();
    return ohacp_test_report("link");
}
