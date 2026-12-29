/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Recording identifiers (spec 5.1): never used twice, whatever happens to the device; nothing is
 * written to the settings during a call. */
#include <string.h>

#include "dev_harness.h"
#include "ohacp_dev_priv.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp_test.h"

#define NEW() ohacp_dev_rec_id_new(&hx_dev)

static void call(uint8_t state)
{
    ohacp_dev_set_call_state(&hx_dev, state, state == OHACP_CALL_ACTIVE ? OHACP_ROUTE_DEVICE : OHACP_ROUTE_NONE,
                             0);
}

static void setup(void)
{
    hx_reset();
    hx_dev.bindings[0].used = 1;
}

static void stored(uint32_t id)
{
    hx_id_setting[0] = 1;
    ohacp_put_u32(hx_id_setting + 1, id);
    hx_id_setting_len = 5;
    hx_reboot();
}

static void test_written_while_ringing(void)
{
    uint32_t id;
    unsigned i, writes;
    setup();
    CHECK(hx_id_writes == 0u);
    call(OHACP_CALL_INCOMING);
    CHECK(hx_id_writes == 1u && hx_id_setting_len == 5);
    call(OHACP_CALL_ACTIVE);
    id = NEW();
    CHECK(id != 0u && (id & 0x80000000u) == 0u);
    for (i = 1; i < 16; i++) {
        CHECK(NEW() == ((id + i) & 0x7FFFFFFFu));
    }
    CHECK(hx_id_writes == 1u);
    NEW(); /* more recordings in one call than were reserved: written now, better than a repeat */
    CHECK(hx_id_writes == 2u);
    call(OHACP_CALL_IDLE);
    /* a few are left: the next call gets a new block before it starts, an outgoing one as well */
    for (i = 0; i < 8; i++) {
        NEW();
    }
    writes = hx_id_writes;
    call(OHACP_CALL_OUTGOING);
    CHECK(hx_id_writes == writes + 1u);
    call(OHACP_CALL_IDLE);
    call(OHACP_CALL_INCOMING);
    CHECK(hx_id_writes == writes + 1u); /* enough left */
}

static void test_not_bound(void)
{
    hx_reset();
    call(OHACP_CALL_INCOMING);
    call(OHACP_CALL_ACTIVE);
    CHECK(hx_id_writes == 0u); /* an earphone nobody uses with an app writes nothing */
}

static void test_never_repeated(void)
{
    uint32_t last = 0, id;
    unsigned boot, i;
    setup();
    stored(1000);
    for (boot = 0; boot < 300; boot++) {
        if (boot % 7u == 3u) {
            CHECK(ohacp_dev_factory_reset(&hx_dev) == 0);
        }
        hx_dev.bindings[0].used = (uint8_t)(boot % 3u != 0u);
        if (boot % 5u != 0u) {
            call(OHACP_CALL_INCOMING);
        }
        for (i = 0; i < boot % 23u; i++) {
            id = NEW();
            CHECK(id > last);
            last = id;
        }
        hx_reboot();
    }
    CHECK(last > 1000u + 300u * 10u && last < 1000u + 300u * 40u);
}

static void test_end_of_range(void)
{
    static const uint32_t expect[] = {0x7FFFFFFEu, 0x7FFFFFFFu, 1u, 2u, 3u};
    unsigned i;
    setup();
    stored(0x7FFFFFFEu);
    for (i = 0; i < sizeof expect / sizeof expect[0]; i++) {
        CHECK(NEW() == expect[i]);
    }
    hx_reboot();
    CHECK(NEW() == 15u); /* 16 reserved: 2 before the end, 14 after it */
    stored(0x7FFFFFF0u);
    CHECK(NEW() == 0x7FFFFFF0u);
    hx_reboot();
    CHECK(NEW() == 1u);
}

static void test_earbuds(void)
{
    uint32_t left, right;
    setup();
    stored(77);
    left = NEW();
    hx_dev.cfg.component = OHACP_COMPONENT_RIGHT;
    right = NEW();
    hx_dev.cfg.component = OHACP_COMPONENT_LEFT;
    CHECK(left == 77u && right == (0x80000000u | 78u));
}

/* Settings wiped or damaged while the device_id stays: starts somewhere else, not from the same point. */
static void test_settings_lost(void)
{
    uint32_t a, b, c;
    setup();
    a = NEW();
    hx_id_setting_len = -1;
    hx_reboot();
    b = NEW();
    hx_id_setting[0] = 9; /* unknown version */
    hx_reboot();
    c = NEW();
    CHECK(a != b && b != c && a != c && a != 0u && b != 0u && c != 0u);
    CHECK(b - a > 16u && c - b > 16u);
    stored(0); /* never written by this code */
    CHECK(NEW() != 0u);
}

static void test_store_fails(void)
{
    uint32_t seen[40];
    unsigned i, k;
    setup();
    stored(500);
    hx_dev.bindings[0].used = 1;
    hx_store_fail = 1;
    call(OHACP_CALL_INCOMING);
    CHECK(hx_id_writes == 1u);
    for (i = 0; i < 40u; i++) { /* random: the counter would repeat after a reboot */
        seen[i] = NEW();
        CHECK(seen[i] != 0u && (seen[i] < 500u || seen[i] > 600u));
        for (k = 0; k < i; k++) {
            CHECK(seen[k] != seen[i]);
        }
    }
    hx_store_fail = 0;
    CHECK(NEW() == 500u); /* works again */
}

static void test_no_storage(void)
{
    uint32_t a, b;
    setup();
    hx_dev.port.setting_load = NULL;
    hx_dev.port.setting_store = NULL;
    call(OHACP_CALL_INCOMING);
    a = NEW();
    b = NEW();
    CHECK(hx_id_writes == 0u && a != 0u && b != 0u && a != b && b != a + 1u);
}

int main(void)
{
    test_written_while_ringing();
    test_not_bound();
    test_never_repeated();
    test_end_of_range();
    test_earbuds();
    test_settings_lost();
    test_store_fails();
    test_no_storage();
    return ohacp_test_report("firmware_rec_id");
}
