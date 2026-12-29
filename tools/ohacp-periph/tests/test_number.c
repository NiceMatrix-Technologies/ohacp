/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Number of the other party (spec 5.12, ADR-0018) on a pair of emulated earbuds: what counts as a
 * number, which call it belongs to, that it stays with the recording (RAM, flash, restart, the other
 * earbud) and never leaves the device in plain text. The messages are checked by tools/conformance.
 */
#include <string.h>

#include "ohacp/ohacp_registry.h"
#include "ohacp_dev_priv.h"
#include "ohacp_test.h"
#include "rig.h"

static int has(const ohacp_call_number_t *n, uint8_t direction, const char *digits)
{
    return n->len == strlen(digits) && (n->len == 0u || (n->direction == direction && memcmp(n->number, digits, n->len) == 0));
}

/* The number the platform reports, as the core takes it. */
static int taken(const char *given, const char *digits)
{
    memset(&rig_dev(0)->rec.call_number, 0, sizeof rig_dev(0)->rec.call_number);
    ohacp_dev_set_call_number(rig_dev(0), OHACP_CALLDIR_INCOMING, given, strlen(given));
    return has(&rig_dev(0)->rec.call_number, OHACP_CALLDIR_INCOMING, digits);
}

static void test_what_is_a_number(void)
{
    rig_setup(0);
    CHECK(taken("+1 (780) 555-0123", RIG_NUMBER) && taken("10086", "10086") && taken("*21*13800000000#", "*21*13800000000#"));
    CHECK(taken("", "") && taken("  ", "") && taken("Alice", "") && taken("sip:7805550123", "") && taken("\xE5\xBC\xA0", ""));
    CHECK(taken("123456789012345678901234", "123456789012345678901234"));  /* 24 */
    CHECK(taken("1234567890123456789012345", ""));
    ohacp_dev_set_call_number(rig_dev(0), 9, "5", 1);
    CHECK(has(&rig_dev(0)->rec.call_number, OHACP_CALLDIR_UNKNOWN, "5"));
    CHECK(rig_dev(0)->rec.number.len == 0u); /* no recording */
}

static void test_which_call(void)
{
    const ohacp_dev_rec_t *r = &rig_dev(0)->rec;
    rig_setup(0);
    rig_record(OHACP_RETAIN_LIVE); /* waits for a call */
    rig_cmd("call in +1 780 555 0123");
    rig_run(200);
    CHECK(r->number.len == 0u); /* only ringing: the wearer may refuse it */
    rig_cmd("hangup");
    rig_run(100);
    rig_cmd("call out 10086");
    rig_cmd("answer");
    rig_run(200);
    CHECK(has(&r->number, OHACP_CALLDIR_OUTGOING, "10086")); /* the first call that was recorded */
    rig_cmd("hangup");
    rig_cmd("call in 12345");
    rig_cmd("answer");
    rig_run(200);
    CHECK(has(&r->number, OHACP_CALLDIR_OUTGOING, "10086"));
    rig_stop();

    rig_record(OHACP_RETAIN_LIVE); /* started in the middle of the call */
    rig_run(100);
    CHECK(has(&r->number, OHACP_CALLDIR_INCOMING, "12345"));
    rig_cmd("hangup");
    rig_stop();

    rig_record(OHACP_RETAIN_LIVE); /* a withheld number, then a call with one */
    rig_cmd("call in");
    rig_cmd("answer");
    rig_run(200);
    rig_cmd("hangup");
    rig_cmd("call in 777");
    rig_cmd("answer");
    rig_run(200);
    CHECK(r->number.len == 0u);
    rig_cmd("hangup");
    rig_stop();

    rig_record(OHACP_RETAIN_LIVE); /* known only after the call was answered (AT+CLCC) */
    rig_cmd("call out");
    rig_cmd("answer");
    rig_run(500);
    ohacp_dev_set_call_number(rig_dev(0), OHACP_CALLDIR_OUTGOING, RIG_NUMBER, strlen(RIG_NUMBER));
    CHECK(has(&r->number, OHACP_CALLDIR_OUTGOING, RIG_NUMBER));
    rig_stop();
}

/* The other earbud goes on with the recording and knows its number. */
static void test_earbud_switch(uint8_t retention)
{
    rig_setup(retention == OHACP_RETAIN_ARCHIVE ? 256u : 0u);
    rig_record(retention);
    rig_cmd("call in +17805550123");
    rig_cmd("answer");
    rig_run(1500);
    CHECK(has(&rig_dev(1)->rec.number, OHACP_CALLDIR_INCOMING, RIG_NUMBER));
    periph_pair_switch(&rig_pair, 100, rig_now);
    rig_run(1500);
    CHECK(rig_pair.primary == 1u && rig_dev(1)->rec.state == OHACP_RECSTATE_CAPTURING);
    CHECK(has(&rig_dev(1)->rec.number, OHACP_CALLDIR_INCOMING, RIG_NUMBER));
#if OHACP_DEV_SPOOL
    if (retention != OHACP_RETAIN_LIVE) {
        CHECK(rig_dev(1)->rec.rslot != OHACP_DEV_NO_SLOT);
        CHECK(has(&rig_dev(1)->rec.srec[rig_dev(1)->rec.rslot].number, OHACP_CALLDIR_INCOMING, RIG_NUMBER));
    }
#endif
}

#if OHACP_DEV_ARCHIVE
static const ohacp_dev_srec_t *find(uint32_t id)
{
    ohacp_dev_session_t s;
    memset(&s, 0, sizeof s);
    s.permissions = OHACP_PERM_STORAGE;
    return ohacp_dev_store_find(rig_dev(0), id, &s);
}

/* On flash: read back after a restart, also when the number came last. */
static void test_flash(int late)
{
    const ohacp_dev_srec_t *e;
    uint32_t id;
    rig_setup(256);
    rig_record(OHACP_RETAIN_ARCHIVE);
    id = rig_dev(0)->rec.id;
    rig_cmd(late ? "call in" : "call in +17805550123");
    rig_cmd("answer");
    rig_run(2000);
    if (late) {
        ohacp_dev_set_call_number(rig_dev(0), OHACP_CALLDIR_INCOMING, RIG_NUMBER, strlen(RIG_NUMBER));
    }
    rig_cmd("hangup"); /* the number may still be waiting to be written */
    rig_stop();
    rig_run(3000);
    e = find(id);
    CHECK(e != NULL && has(&e->number, OHACP_CALLDIR_INCOMING, RIG_NUMBER));
    rig_restart();
    e = find(id);
    CHECK(e != NULL && has(&e->number, OHACP_CALLDIR_INCOMING, RIG_NUMBER));
}
#endif

int main(void)
{
    test_what_is_a_number();
    test_which_call();
    test_earbud_switch(OHACP_RETAIN_LIVE);
#if OHACP_DEV_SPOOL
    test_earbud_switch(OHACP_RETAIN_SPOOL);
#endif
#if OHACP_DEV_ARCHIVE
    test_earbud_switch(OHACP_RETAIN_ARCHIVE);
    test_flash(0);
    test_flash(1);
#endif
    CHECK(!rig_plain_seen);
    periph_pair_close(&rig_pair);
    return ohacp_test_report("periph_number");
}
