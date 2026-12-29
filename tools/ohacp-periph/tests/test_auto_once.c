/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Automatic recording makes one recording per call (spec 5.9): once it was stopped, none starts by itself
 * in the rest of the call, on either earbud. The next call is recorded again. */
#include "ohacp/ohacp_registry.h"
#include "ohacp_test.h"
#include "rig.h"

#define primary() ((unsigned)rig_pair.primary)

/* The primary earbud is recording, and only that one. */
static int recording(void)
{
    return rig_dev(primary())->rec.capturing && !rig_dev(1u - primary())->rec.capturing;
}

static int nothing(void)
{
    return rig_dev(0)->rec.state == OHACP_RECSTATE_STOPPED && rig_dev(1)->rec.state == OHACP_RECSTATE_STOPPED;
}

static void begin(void)
{
    static const uint8_t blob[] = {1, 1, OHACP_RETAIN_SPOOL, 1, 1, OHACP_LAYOUT_DUAL, OHACP_CODEC_IMA_ADPCM,
                                   OHACP_RATE_8000, OHACP_DUR_20MS, 0, 0};
    rig_setup(0);
    CHECK(ohacp_dev_policy_sync(rig_dev(0), blob, sizeof blob) == 0);
    CHECK(ohacp_dev_policy_sync(rig_dev(1), blob, sizeof blob) == 0);
    rig_run(200);
}

static void call(void)
{
    rig_cmd("call in");
    rig_run(500);
    rig_cmd("answer");
    rig_run(1000);
}

static void hangup(void)
{
    rig_cmd("hangup");
    rig_run(1000);
    CHECK(nothing());
}

/* STOP_RECORDING of a client, wherever the call is. */
static void stop(void)
{
    ohacp_dev_rec_finish(rig_dev(primary()), OHACP_SEGEND_RECORDING_STOP, OHACP_RECREASON_CLIENT, NULL);
    rig_run(500);
    CHECK(rig_dev(primary())->rec.state == OHACP_RECSTATE_STOPPED);
}

static void to_phone_and_back(void)
{
    rig_cmd("route phone");
    rig_run(2000);
    rig_cmd("route ear");
    rig_run(2000);
}

static void to_other_earbud(void)
{
    unsigned was = primary();
    periph_pair_switch(&rig_pair, 150, rig_now);
    rig_run(2000);
    CHECK(primary() != was);
}

static void call_is_recorded(void)
{
    call();
    CHECK(recording());
    hangup();
}

/* The same for a call that is active at once: no ringing tells the earphone that it is a new one. */
static void sudden_call_is_recorded(void)
{
    rig_cmd("answer");
    rig_run(1000);
    CHECK(recording());
    hangup();
}

/* Call audio leaves the earphone and comes back: still one recording. */
static void test_route(void)
{
    uint32_t id;
    begin();
    call();
    id = rig_dev(0)->rec.id;
    to_phone_and_back();
    CHECK(recording() && rig_dev(0)->rec.id == id);
    stop();
    to_phone_and_back();
    CHECK(nothing());
    rig_cmd("hold");
    rig_run(500);
    rig_cmd("resume");
    rig_run(500);
    CHECK(nothing());
    hangup();
    sudden_call_is_recorded();
}

/* Stopped while the call was on the phone or on hold. */
static void test_stopped_away(void)
{
    begin();
    call();
    rig_cmd("route phone");
    rig_run(1000);
    stop();
    rig_cmd("route ear");
    rig_run(1000);
    CHECK(nothing());
    hangup();
    call();
    rig_cmd("hold");
    rig_run(1000);
    stop();
    rig_cmd("resume");
    rig_run(1000);
    CHECK(nothing());
    hangup();
    call_is_recorded();
}

/* A call that comes to the earphone late has had no recording yet: it gets one. */
static void test_comes_late(void)
{
    begin();
    periph_set_call(&rig_pair.ear[0], OHACP_CALL_ACTIVE, OHACP_ROUTE_OTHER, OHACP_SCO_UNKNOWN);
    rig_run(1000);
    CHECK(nothing());
    rig_cmd("route ear");
    rig_run(1000);
    CHECK(recording());
    hangup();
}

/* The user starts again after the stop: that recording is the user's and goes on as usual. */
static void test_started_again(void)
{
    uint32_t id;
    begin();
    call();
    stop();
    rig_record(OHACP_RETAIN_SPOOL);
    rig_run(500);
    CHECK(recording());
    id = rig_dev(0)->rec.id;
    to_phone_and_back();
    CHECK(recording() && rig_dev(0)->rec.id == id);
    stop();
    to_phone_and_back();
    CHECK(nothing());
    hangup();
    call_is_recorded();
}

/* The other earbud takes over, back and forth. */
static void test_switch(void)
{
    begin();
    call();
    stop();
    to_other_earbud();
    CHECK(nothing());
    to_phone_and_back();
    CHECK(nothing());
    to_other_earbud();
    CHECK(nothing());
    to_phone_and_back();
    CHECK(nothing());
    hangup();
    call_is_recorded();
    /* the call ends on the earbud it was stopped on, or on the other one: neither keeps it in mind */
    call();
    stop();
    hangup();
    to_other_earbud();
    sudden_call_is_recorded();
    call();
    stop();
    to_other_earbud();
    hangup();
    to_other_earbud();
    sudden_call_is_recorded();
}

/* Stopped after the role switch, before the call has reached the new primary. */
static void test_stopped_on_the_way(void)
{
    begin();
    call();
    periph_pair_switch(&rig_pair, 3000, rig_now);
    rig_run(1500);
    CHECK(primary() == 1u && rig_pair.moving && rig_dev(1)->rec.state == OHACP_RECSTATE_ARMED);
    stop();
    rig_run(3000);
    CHECK(!rig_pair.moving && nothing());
    hangup();
    call_is_recorded();
}

/* The old primary hears only later that the call has left it: that is not the end of the call. */
static void test_late_report(void)
{
    begin();
    call();
    stop();
    to_other_earbud();
    periph_set_call(&rig_pair.ear[0], OHACP_CALL_ACTIVE, OHACP_ROUTE_OTHER, OHACP_SCO_UNKNOWN);
    rig_run(1000);
    periph_set_call(&rig_pair.ear[0], OHACP_CALL_IDLE, OHACP_ROUTE_NONE, OHACP_SCO_UNKNOWN);
    rig_run(1000);
    to_other_earbud();
    CHECK(primary() == 0u && nothing());
    hangup();
    call_is_recorded();
}

/* The primary disappears without warning, long after the stop. */
static void test_lost(void)
{
    begin();
    call();
    stop();
    rig_run(40000);
    periph_pair_lose(&rig_pair, 3000, rig_now);
    rig_run(5000);
    CHECK(primary() == 1u && nothing());
    to_phone_and_back();
    CHECK(nothing());
    periph_pair_return(&rig_pair, rig_now); /* during the same call, with empty memory */
    rig_run(1500);
    to_other_earbud();
    to_phone_and_back();
    CHECK(primary() == 0u && nothing());
    hangup();
    call_is_recorded();
}

/* The call does not come to the new primary: the next one is recorded, without ringing after 30 s. */
static void test_lost_call_over(void)
{
    begin();
    call();
    stop();
    periph_pair_lose(&rig_pair, 3600000, rig_now);
    rig_run(5000);
    rig_pair.moving = 0;
    call_is_recorded();

    begin();
    call();
    stop();
    periph_pair_lose(&rig_pair, 3600000, rig_now);
    rig_run(31000);
    rig_pair.moving = 0;
    sudden_call_is_recorded();
}

/* Stopped, then the earbuds lose each other and the call ends: the other earbud does not know it is
 * over, and takes over much later. */
static void test_apart(void)
{
    begin();
    call();
    stop();
    periph_pair_link(&rig_pair, 0, rig_now);
    hangup();
    rig_run(40000);
    periph_pair_lose(&rig_pair, 0, rig_now);
    rig_run(100);
    CHECK(primary() == 1u);
    sudden_call_is_recorded();
}

int main(void)
{
    test_route();
    test_stopped_away();
    test_comes_late();
    test_started_again();
    test_switch();
    test_stopped_on_the_way();
    test_late_report();
    test_lost();
    test_lost_call_over();
    test_apart();
    periph_pair_close(&rig_pair);
    return ohacp_test_report("periph_auto_once");
}
