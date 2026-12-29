/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Device settings (spec 3.11, 3.12): which offers and values are accepted, capability pages, state. */
#include <string.h>

#include "ohacp/ohacp_msg_caps.h"
#include "ohacp/ohacp_msg_settings.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"
#include "ohacp_test.h"

static ohacp_setting_t entry(uint8_t id, const char *bytes, size_t len)
{
    ohacp_setting_t s;
    s.id = id;
    s.len = (uint8_t)len;
    s.val = (const uint8_t *)bytes;
    return s;
}

#define E(id, lit) entry(id, "" lit, sizeof(lit) - 1u)

static int cap_ok(ohacp_setting_t c)
{
    return ohacp_setting_cap_valid(&c);
}

static int ok(ohacp_setting_t c, ohacp_setting_t v)
{
    return ohacp_setting_valid(&c, &v);
}

static void test_offers(void)
{
    CHECK(cap_ok(E(OHACP_SET_EQ_PRESET, "\x00\x01\xFF")) && !cap_ok(E(OHACP_SET_EQ_PRESET, "\x00")));
    CHECK(!cap_ok(E(OHACP_SET_EQ_PRESET, "\x00\x01\x00")));                       /* twice */
    CHECK(cap_ok(E(OHACP_SET_EQ_CUSTOM, "\x0C\x3E\x00\xFA\x00")));                /* 62, 250 Hz */
    CHECK(!cap_ok(E(OHACP_SET_EQ_CUSTOM, "\x0C\xFA\x00\x3E\x00")));               /* falling */
    CHECK(!cap_ok(E(OHACP_SET_EQ_CUSTOM, "\x0C\x3E\x00\xFA")) && !cap_ok(E(OHACP_SET_EQ_CUSTOM, "\x0C")));
    CHECK(!cap_ok(E(OHACP_SET_EQ_CUSTOM, "\x19\x3E\x00")) && !cap_ok(E(OHACP_SET_EQ_CUSTOM, "\x00\x3E\x00")));
    CHECK(!cap_ok(E(OHACP_SET_EQ_CUSTOM, "\x0C\x0A\x00")) && !cap_ok(E(OHACP_SET_EQ_CUSTOM, "\x0C\x80\x57"))); /* 10 Hz, 22400 Hz */
    CHECK(cap_ok(E(OHACP_SET_KEYS, "\x03\x03\x00\x00\x00")) && !cap_ok(E(OHACP_SET_KEYS, "\x00\x03\x00\x00\x00")));
    CHECK(!cap_ok(E(OHACP_SET_KEYS, "\x40\x03\x00\x00\x00")) && !cap_ok(E(OHACP_SET_KEYS, "\x03\x01\x00\x00\x00")));
    CHECK(cap_ok(E(OHACP_SET_LOW_LATENCY, "")) && !cap_ok(E(OHACP_SET_LOW_LATENCY, "\x01")));
    CHECK(cap_ok(E(OHACP_SET_PROMPT_VOLUME, "\x0A")) && !cap_ok(E(OHACP_SET_PROMPT_VOLUME, "\x00")));
    CHECK(cap_ok(E(OHACP_SET_PROMPT_LANGUAGE, "en,zh-Hans")) && !cap_ok(E(OHACP_SET_PROMPT_LANGUAGE, "en-US")));
    CHECK(!cap_ok(E(OHACP_SET_PROMPT_LANGUAGE, "en,,zh")) && !cap_ok(E(OHACP_SET_PROMPT_LANGUAGE, ",en,zh")));
    CHECK(!cap_ok(E(OHACP_SET_PROMPT_LANGUAGE, "en,zh,")) && !cap_ok(E(OHACP_SET_PROMPT_LANGUAGE, "en, zh")));
    CHECK(cap_ok(E(OHACP_SET_NAME, "\x20")) && !cap_ok(E(OHACP_SET_NAME, "\x21")) && !cap_ok(E(OHACP_SET_NAME, "\x07")));
    CHECK(!cap_ok(E(0, "")) && !cap_ok(E(11, "")) && !cap_ok(E(200, "\x01"))); /* of a later version */
}

static void test_values(void)
{
    ohacp_setting_t c = E(OHACP_SET_EQ_PRESET, "\x00\x01\xFF");
    CHECK(ok(c, E(OHACP_SET_EQ_PRESET, "\xFF")) && !ok(c, E(OHACP_SET_EQ_PRESET, "\x02")));
    CHECK(!ok(c, E(OHACP_SET_EQ_PRESET, "")) && !ok(c, E(OHACP_SET_EQ_PRESET, "\x01\x01")));
    CHECK(!ok(c, E(OHACP_SET_AUTO_OFF, "\x01")));
    c = E(OHACP_SET_EQ_CUSTOM, "\x0C\x3E\x00\xFA\x00"); /* 12 dB: +-24 half dB */
    CHECK(ok(c, E(OHACP_SET_EQ_CUSTOM, "\x18\xE8")) && !ok(c, E(OHACP_SET_EQ_CUSTOM, "\x19\x00")));
    CHECK(!ok(c, E(OHACP_SET_EQ_CUSTOM, "\x00\xE7")) && !ok(c, E(OHACP_SET_EQ_CUSTOM, "\x00\x80")));
    CHECK(!ok(c, E(OHACP_SET_EQ_CUSTOM, "\x00")) && !ok(c, E(OHACP_SET_EQ_CUSTOM, "\x00\x00\x00")));
    c = E(OHACP_SET_KEYS, "\x0A\x07\x00\x00\x80"); /* double tap, long press; functions 0, 1, 2, 31 */
    CHECK(ok(c, E(OHACP_SET_KEYS, "\x00\x01\x02\x1F")) && !ok(c, E(OHACP_SET_KEYS, "\x00\x01\x02\x03")));
    CHECK(!ok(c, E(OHACP_SET_KEYS, "\x00\x01\x02\x20")) && !ok(c, E(OHACP_SET_KEYS, "\x00\x01")));
    c = E(OHACP_SET_WEAR_DETECTION, "");
    CHECK(ok(c, E(OHACP_SET_WEAR_DETECTION, "\x01")) && !ok(c, E(OHACP_SET_WEAR_DETECTION, "\x02")));
    c = E(OHACP_SET_AUTO_OFF, "\x00\x0A\x1E");
    CHECK(ok(c, E(OHACP_SET_AUTO_OFF, "\x1E")) && !ok(c, E(OHACP_SET_AUTO_OFF, "\x14")));
    c = E(OHACP_SET_PROMPT_VOLUME, "\x0A");
    CHECK(ok(c, E(OHACP_SET_PROMPT_VOLUME, "\x00")) && ok(c, E(OHACP_SET_PROMPT_VOLUME, "\x0A")) &&
          !ok(c, E(OHACP_SET_PROMPT_VOLUME, "\x0B")));
    c = E(OHACP_SET_PROMPT_LANGUAGE, "en,zh-Hans");
    CHECK(ok(c, E(OHACP_SET_PROMPT_LANGUAGE, "\x01")) && !ok(c, E(OHACP_SET_PROMPT_LANGUAGE, "\x02")));
}

static void test_names(void)
{
    ohacp_setting_t c = E(OHACP_SET_NAME, "\x14"); /* 20 bytes */
    CHECK(ok(c, E(OHACP_SET_NAME, "My earphones")) && ok(c, E(OHACP_SET_NAME, "\xE6\x88\x91\xE7\x9A\x84\xE8\x80\xB3\xE6\x9C\xBA")));
    CHECK(ok(c, E(OHACP_SET_NAME, "\xF0\x9F\x8E\xA7")) && ok(c, E(OHACP_SET_NAME, "12345678901234567890")));
    CHECK(!ok(c, E(OHACP_SET_NAME, "123456789012345678901")) && !ok(c, E(OHACP_SET_NAME, "")));
    CHECK(!ok(c, E(OHACP_SET_NAME, "a\nb")) && !ok(c, E(OHACP_SET_NAME, "a\x7F")) && !ok(c, E(OHACP_SET_NAME, "\xC2\x85")));
    CHECK(!ok(c, E(OHACP_SET_NAME, "\xE6\x88")) && !ok(c, E(OHACP_SET_NAME, "\x88")));               /* cut */
    CHECK(!ok(c, E(OHACP_SET_NAME, "\xC0\xAF")) && !ok(c, E(OHACP_SET_NAME, "\xE0\x80\xAF")));       /* overlong */
    CHECK(!ok(c, E(OHACP_SET_NAME, "\xED\xA0\x80")) && !ok(c, E(OHACP_SET_NAME, "\xF4\x90\x80\x80"))); /* surrogate, beyond */
}

static void test_lists(void)
{
    static const uint8_t list[] = {4, 1, 1, 5, 0, 10, 2, 'h', 'i'};
    ohacp_setting_iter_t it;
    ohacp_setting_t s;
    size_t n;
    int seen = 0;
    ohacp_setting_iter_init(&it, list, sizeof list);
    while (ohacp_setting_next(&it, &s) == 1) {
        seen++;
    }
    CHECK(seen == 3 && ohacp_setting_find(list, sizeof list, 10, &s) && s.len == 2u && s.val[0] == 'h');
    CHECK(!ohacp_setting_find(list, sizeof list, 9, &s));
    for (n = 1; n < sizeof list; n++) { /* cut short anywhere: never read past the end */
        int rc;
        ohacp_setting_iter_init(&it, list, n);
        while ((rc = ohacp_setting_next(&it, &s)) == 1) {
            CHECK(s.val + s.len <= list + n);
        }
        CHECK(rc == ((n == 3u || n == 5u) ? 0 : OHACP_E_MALFORMED));
    }
}

static void test_caps(void)
{
    static const uint8_t offers[] = {OHACP_SET_LOW_LATENCY, 0, OHACP_SET_NAME, 1, 20};
    static ohacp_caps_t a, b;
    uint8_t page[400], got[OHACP_CAPS_SETTINGS_MAX];
    uint16_t n = 0;
    ohacp_wr_t w;
    size_t base;
    ohacp_caps_init(&a);
    strcpy(a.model, "X");
    a.settings = offers;
    a.settings_len = sizeof offers;
    a.actions = 1;
    a.find_parts = OHACP_PART_LEFT | OHACP_PART_RIGHT;
    ohacp_wr_init(&w, page, sizeof page);
    ohacp_caps_write_page(&w, 0, 0, &a);
    ohacp_caps_write_settings(&w, &a);
    ohacp_caps_init(&b);
    CHECK(!w.err && ohacp_caps_read_page(page, w.pos, &b) == OHACP_OK);
    CHECK(ohacp_caps_read_settings(page, w.pos, got, sizeof got, &n) == OHACP_OK);
    CHECK(n == sizeof offers && memcmp(got, offers, sizeof offers) == 0);
    CHECK(b.actions == 1u && b.find_parts == 3u);
    /* a setting of a later version, one that makes no sense and one offered twice are left out */
    base = w.pos;
    memcpy(page + base, "\x0E\x03\x63\x01\x02" "\x0E\x02\x0A\x05" "\x0E\x02\x0A\x10" "\x0E\x01\x04", 5 + 4 + 4 + 3);
    ohacp_caps_init(&b);
    CHECK(ohacp_caps_read_page(page, base + 16u, &b) == OHACP_OK);
    n = 0;
    CHECK(ohacp_caps_read_settings(page, base + 16u, got, sizeof got, &n) == OHACP_OK);
    CHECK(n == sizeof offers + 2u && got[sizeof offers] == OHACP_SET_WEAR_DETECTION);
    /* a second page adds to the first; what does not fit is left out, what was there stays */
    CHECK(ohacp_caps_read_settings(page, base + 16u, got, sizeof got, &n) == OHACP_OK && n == sizeof offers + 2u);
    n = 0;
    CHECK(ohacp_caps_read_settings(page, base + 16u, got, 4, &n) == OHACP_OK && n == 4u &&
          got[0] == OHACP_SET_LOW_LATENCY && got[2] == OHACP_SET_WEAR_DETECTION);
    CHECK(ohacp_caps_read_page(page, base + 1u, &b) == OHACP_E_MALFORMED);
    CHECK(ohacp_caps_read_settings(page, base + 1u, got, sizeof got, &n) == OHACP_E_MALFORMED);
    CHECK(ohacp_caps_read_settings((const uint8_t *)"\x00\x00\x0E\x00", 4, got, sizeof got, &n) == OHACP_E_MALFORMED);
}

static void test_state(void)
{
    static const uint8_t body[7] = {80, 2, 0xFF, 0, 101, 1, 9};
    uint8_t out[6];
    ohacp_device_state_t s;
    ohacp_wr_t w;
    CHECK(ohacp_device_state_read(body, 5, &s) == OHACP_E_MALFORMED);
    CHECK(ohacp_device_state_read(body, 7, &s) == OHACP_OK); /* longer: a later version */
    CHECK(s.part[0].level == 80u && s.part[0].state == OHACP_PARTSTATE_WORN && s.part[1].level == OHACP_LEVEL_UNKNOWN);
    CHECK(s.part[2].level == OHACP_LEVEL_UNKNOWN && s.part[2].state == OHACP_PARTSTATE_CHARGING); /* 101 %: no level */
    ohacp_wr_init(&w, out, sizeof out);
    ohacp_device_state_write(&w, &s);
    CHECK(!w.err && w.pos == OHACP_DEVICE_STATE_LEN && memcmp(out, body, 4) == 0);
}

int main(void)
{
    test_offers();
    test_values();
    test_names();
    test_lists();
    test_caps();
    test_state();
    return ohacp_test_report("proto_settings");
}
