/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Noise control bodies and checks (spec 3.10, vectors 01 V4). */
#include <string.h>

#include "ohacp/ohacp_msg_caps.h"
#include "ohacp/ohacp_msg_noise.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"
#include "ohacp_test.h"

static uint8_t buf[64];

static size_t hex(const char *h)
{
    return ohacp_test_hex(h, buf, sizeof buf);
}

static void test_vectors(void)
{
    uint8_t out[64], want[64];
    size_t n;
    ohacp_wr_t w;
    ohacp_caps_t c, back;
    ohacp_noise_state_t st;

    /* NOISE_CAP TLV inside a capabilities page */
    ohacp_caps_init(&c);
    c.has_noise = 1u;
    c.noise.modes = OHACP_NOISECAP_ANC | OHACP_NOISECAP_TRANSPARENCY | OHACP_NOISECAP_UPLINK_NR;
    c.noise.anc_levels = 3u;
    c.noise.transparency_levels = 2u;
    ohacp_wr_init(&w, out, sizeof out);
    ohacp_caps_write_page(&w, 0, 0, &c);
    n = ohacp_test_hex("0c 03 07 03 02", want, sizeof want);
    {
        size_t i, found = 0;
        for (i = 2; i + n <= w.pos; i++) {
            found += memcmp(out + i, want, n) == 0 ? 1u : 0u;
        }
        CHECK(found == 1u); /* the TLV appears once in the page */
    }
    ohacp_caps_init(&back);
    CHECK(ohacp_caps_read_page(out, w.pos, &back) == OHACP_OK);
    CHECK(back.has_noise == 1u && back.noise.modes == 0x07u && back.noise.anc_levels == 3u &&
          back.noise.transparency_levels == 2u);

    /* SET request body and NOISE_STATE body */
    memset(&st, 0, sizeof st);
    st.listen = OHACP_LISTEN_ANC;
    st.level = 2u;
    st.uplink_nr = 1u;
    ohacp_wr_init(&w, out, sizeof out);
    ohacp_noise_set_write(&w, &st);
    n = hex("01 02 01");
    CHECK_MEM(out, w.pos, buf, n);
    st.flags = OHACP_NOISEFLAG_UPLINK_NR_STOPPED;
    ohacp_wr_init(&w, out, sizeof out);
    ohacp_noise_state_write(&w, &st);
    n = hex("01 02 01 01");
    CHECK_MEM(out, w.pos, buf, n);
    memset(&st, 0xAA, sizeof st);
    CHECK(ohacp_noise_state_read(buf, n, &st) == OHACP_OK);
    CHECK(st.listen == 1u && st.level == 2u && st.uplink_nr == 1u && st.flags == 1u);
    CHECK(ohacp_noise_state_read(buf, 3, &st) == OHACP_E_MALFORMED);
    CHECK(ohacp_noise_set_read(buf, 2, &st) == OHACP_E_MALFORMED);
}

static void test_checks(void)
{
    ohacp_noise_cap_t all = {0x07u, 3u, 2u}, no_transp = {0x05u, 3u, 0u}, fixed = {0x01u, 0u, 0u};
    ohacp_noise_state_t q;
    CHECK(ohacp_noise_set_read(buf, hex("02 00 00"), &q) == OHACP_OK);
    CHECK(ohacp_noise_check(&no_transp, &q) == OHACP_ST_UNSUPPORTED);
    CHECK(ohacp_noise_set_read(buf, hex("01 04 00"), &q) == OHACP_OK);
    CHECK(ohacp_noise_check(&all, &q) == OHACP_ST_UNSUPPORTED);
    CHECK(ohacp_noise_set_read(buf, hex("00 00 02"), &q) == OHACP_OK);
    CHECK(ohacp_noise_check(&all, &q) == OHACP_ST_INVALID_PARAM);
    /* allowed combinations */
    CHECK(ohacp_noise_set_read(buf, hex("01 02 01"), &q) == OHACP_OK);
    CHECK(ohacp_noise_check(&all, &q) == OHACP_ST_OK);
    CHECK(ohacp_noise_check(&no_transp, &q) == OHACP_ST_OK);
    CHECK(ohacp_noise_check(&fixed, &q) == OHACP_ST_UNSUPPORTED); /* no uplink NR offered */
    /* a single-level mode takes level 0 (default) or 1 only; off takes level 0 only */
    q.uplink_nr = 0u;
    q.level = 1u;
    CHECK(ohacp_noise_check(&fixed, &q) == OHACP_ST_OK);
    q.level = 2u;
    CHECK(ohacp_noise_check(&fixed, &q) == OHACP_ST_UNSUPPORTED);
    q.listen = OHACP_LISTEN_OFF;
    q.level = 0u;
    CHECK(ohacp_noise_check(&fixed, &q) == OHACP_ST_OK);
    q.level = 1u;
    CHECK(ohacp_noise_check(&fixed, &q) == OHACP_ST_UNSUPPORTED);
    q.listen = 3u;
    q.level = 0u;
    CHECK(ohacp_noise_check(&all, &q) == OHACP_ST_INVALID_PARAM);
}

int main(void)
{
    test_vectors();
    test_checks();
    return ohacp_test_report("proto_noise");
}
