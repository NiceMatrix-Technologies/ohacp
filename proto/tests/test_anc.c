/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Bodies of ANC_MEASURE and ANC_LOAD (spec 3.13): layout and limits. */
#include <string.h>

#include "ohacp/ohacp_msg_anc.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"
#include "ohacp_test.h"

static const ohacp_anc_measure_t SWEEP = {OHACP_STIMULUS_SWEEP, 0, 4, 2000, 250, 20, 8000, 309047},
                                 SILENT = {OHACP_STIMULUS_SILENT, OHACP_MEASUREFLAG_KEEP_LISTENING, 1, 10000, 0, 0, 0, 0};

static void test_measure(void)
{
    uint8_t out[32], want[32];
    ohacp_anc_measure_t m;
    ohacp_wr_t w;
    ohacp_wr_init(&w, out, sizeof out);
    ohacp_anc_measure_write(&w, &SWEEP);
    CHECK_MEM(out, w.pos, want, ohacp_test_hex("01 00 04 00 d0 07 fa 00 14 00 40 1f 37 b7 04 00", want, sizeof want));
    out[3] = 9; /* reserved: ignored */
    CHECK(ohacp_anc_measure_read(out, 16, &m) == OHACP_OK);
    CHECK(m.stimulus == 1u && m.flags == 0u && m.repeats == 4u && m.duration_ms == 2000u && m.pause_ms == 250u &&
          m.start_hz == 20u && m.amplitude == 8000u && m.growth == 309047u);
    CHECK(ohacp_anc_measure_read(out, 15, &m) == OHACP_E_MALFORMED);
}

static int ok(ohacp_anc_measure_t m)
{
    return ohacp_anc_measure_ok(&m, 48000);
}

#define WITH(base, field, value, want) \
    do { \
        ohacp_anc_measure_t m_ = (base); \
        m_.field = (value); \
        CHECK(ok(m_) == (want)); \
    } while (0)

static void test_limits(void)
{
    CHECK(ok(SWEEP) && ok(SILENT));
    WITH(SWEEP, stimulus, 2, 0);
    WITH(SWEEP, flags, OHACP_MEASUREFLAG_KEEP_LISTENING, 0);
    WITH(SWEEP, flags, 0x80, 1); /* reserved: ignored */
    WITH(SWEEP, repeats, 0, 0);
    WITH(SWEEP, repeats, 1, 1);
    WITH(SWEEP, repeats, 16, 1);
    WITH(SWEEP, repeats, 17, 0);
    WITH(SWEEP, duration_ms, 99, 0);
    WITH(SWEEP, duration_ms, 100, 1);
    WITH(SWEEP, duration_ms, 60000, 1);
    WITH(SWEEP, duration_ms, 60001, 0);
    WITH(SWEEP, pause_ms, 5000, 1);
    WITH(SWEEP, pause_ms, 5001, 0);
    WITH(SWEEP, start_hz, 0, 0);
    WITH(SWEEP, start_hz, 1, 1);
    WITH(SWEEP, start_hz, 23999, 1);
    WITH(SWEEP, start_hz, 24000, 0);
    WITH(SWEEP, amplitude, 0, 0);
    WITH(SWEEP, amplitude, 32767, 1);
    WITH(SWEEP, amplitude, 32768, 0);
    WITH(SWEEP, growth, 0, 1);
    WITH(SILENT, duration_ms, 60001, 0);
    WITH(SILENT, repeats, 2, 0);
    WITH(SILENT, pause_ms, 1, 0);
    WITH(SILENT, start_hz, 1, 0);
    WITH(SILENT, amplitude, 1, 0);
    WITH(SILENT, growth, 1, 0);
}

static void test_load(void)
{
    static const uint8_t data[3] = {0xAA, 0xBB, 0xCC};
    ohacp_anc_load_t a = {100, 392, data, 3}, b;
    uint8_t out[16], want[16];
    ohacp_wr_t w;
    ohacp_wr_init(&w, out, sizeof out);
    ohacp_anc_load_write(&w, &a);
    CHECK_MEM(out, w.pos, want, ohacp_test_hex("64 00 88 01 aa bb cc", want, sizeof want));
    CHECK(ohacp_anc_load_read(out, 7, &b) == OHACP_OK);
    CHECK(b.offset == 100u && b.total == 392u && b.len == 3u && memcmp(b.data, data, 3) == 0);
    CHECK(ohacp_anc_load_read(out, 4, &b) == OHACP_E_MALFORMED); /* no data */
    CHECK(ohacp_anc_load_read(out, 3, &b) == OHACP_E_MALFORMED);
    ohacp_put_u16(out, 389);
    CHECK(ohacp_anc_load_read(out, 7, &b) == OHACP_OK); /* the last bytes */
    ohacp_put_u16(out, 390);
    CHECK(ohacp_anc_load_read(out, 7, &b) == OHACP_E_MALFORMED);
    ohacp_put_u16(out, 0xFFFF);
    CHECK(ohacp_anc_load_read(out, 7, &b) == OHACP_E_MALFORMED);
    ohacp_put_u16(out, 0);
    ohacp_put_u16(out + 2, 31);
    CHECK(ohacp_anc_load_read(out, 7, &b) == OHACP_E_MALFORMED);
    ohacp_put_u16(out + 2, 393);
    CHECK(ohacp_anc_load_read(out, 7, &b) == OHACP_E_MALFORMED);
}

int main(void)
{
    test_measure();
    test_limits();
    test_load();
    return ohacp_test_report("anc");
}
