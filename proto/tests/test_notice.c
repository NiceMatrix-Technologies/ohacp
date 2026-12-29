/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Call recording notice bodies (spec 5.11, vectors 01 V5) and the CRC-32. */
#include <string.h>

#include "ohacp/ohacp_msg_caps.h"
#include "ohacp/ohacp_msg_notice.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"
#include "ohacp_test.h"

static int contains(const uint8_t *hay, size_t n, const uint8_t *needle, size_t m)
{
    size_t i;
    for (i = 0; i + m <= n; i++) {
        if (memcmp(hay + i, needle, m) == 0) {
            return 1;
        }
    }
    return 0;
}

static void test_crc(void)
{
    const uint8_t check[] = "123456789";
    uint32_t a = ohacp_crc32(0, check, 4);
    CHECK(ohacp_crc32(0, check, 9) == 0xCBF43926u);
    CHECK(ohacp_crc32(a, check + 4, 5) == 0xCBF43926u); /* chained blocks */
    CHECK(ohacp_crc32(0, check, 0) == 0u);
}

static void test_vectors(void)
{
    uint8_t out[64], want[64];
    size_t n;
    ohacp_wr_t w;
    ohacp_caps_t c, back;
    ohacp_notice_state_t st, st2;
    ohacp_notice_write_t wr;
    ohacp_notice_evt_t ev;
    const uint8_t data[2] = {0xaa, 0xbb};

    ohacp_caps_init(&c);
    c.has_notice = 1u;
    c.notice.flags = OHACP_NOTICECAP_UPLINK | OHACP_NOTICECAP_LOCAL | OHACP_NOTICECAP_WRITABLE;
    c.notice.max_ms = 8000u;
    ohacp_wr_init(&w, out, sizeof out);
    ohacp_caps_write_page(&w, 0, 0, &c);
    n = ohacp_test_hex("0d 03 07 40 1f", want, sizeof want);
    CHECK(contains(out, w.pos, want, n));
    CHECK(ohacp_caps_read_page(out, w.pos, &back) == OHACP_OK);
    CHECK(back.has_notice && back.notice.flags == 0x07u && back.notice.max_ms == 8000u);

    memset(&st, 0, sizeof st);
    st.enabled = 1u;
    st.clip_ms = 3000u;
    st.clip_crc = 0xCBF43926u;
    st.lang_len = 2u;
    memcpy(st.lang, "en", 2);
    ohacp_wr_init(&w, out, sizeof out);
    ohacp_notice_state_write(&w, &st);
    n = ohacp_test_hex("01 00 b8 0b 26 39 f4 cb 02 65 6e", want, sizeof want);
    CHECK_MEM(out, w.pos, want, n);
    CHECK(ohacp_notice_state_read(want, n, &st2) == OHACP_OK);
    CHECK(st2.enabled == 1u && st2.clip_ms == 3000u && st2.clip_crc == 0xCBF43926u && st2.lang_len == 2u &&
          memcmp(st2.lang, "en", 2) == 0);
    CHECK(ohacp_notice_state_read(want, n - 1u, &st2) == OHACP_E_MALFORMED); /* tag cut short */
    want[8] = 36u;
    CHECK(ohacp_notice_state_read(want, sizeof want, &st2) == OHACP_E_MALFORMED); /* tag too long */

    memset(&wr, 0, sizeof wr);
    wr.total = 168u;
    wr.crc = 0xCBF43926u;
    wr.lang_len = 2u;
    wr.lang = (const uint8_t *)"en";
    wr.data = data;
    wr.data_len = sizeof data;
    ohacp_wr_init(&w, out, sizeof out);
    ohacp_notice_write_write(&w, &wr);
    n = ohacp_test_hex("00 00 00 00 a8 00 00 00 26 39 f4 cb 02 65 6e aa bb", want, sizeof want);
    CHECK_MEM(out, w.pos, want, n);
    memset(&wr, 0, sizeof wr);
    CHECK(ohacp_notice_write_read(want, n, &wr) == OHACP_OK);
    CHECK(wr.offset == 0u && wr.total == 168u && wr.crc == 0xCBF43926u && wr.lang_len == 2u &&
          wr.data_len == 2u && wr.data[0] == 0xaau && memcmp(wr.lang, "en", 2) == 0);
    CHECK(ohacp_notice_write_read(want, 14u, &wr) == OHACP_E_MALFORMED); /* tag cut short */

    ev.recording_id = 0x102u;
    ev.result = OHACP_NOTICE_PLAYED;
    ohacp_wr_init(&w, out, sizeof out);
    ohacp_notice_evt_write(&w, &ev);
    n = ohacp_test_hex("02 01 00 00 00", want, sizeof want);
    CHECK_MEM(out, w.pos, want, n);
    CHECK(ohacp_notice_evt_read(want, n, &ev) == OHACP_OK && ev.recording_id == 0x102u);
    CHECK(ohacp_notice_evt_read(want, 4u, &ev) == OHACP_E_MALFORMED);
}

static void test_sizes(void)
{
    CHECK(ohacp_notice_max_bytes(8000u) == 400u * OHACP_NOTICE_FRAME_BYTES);
    CHECK(ohacp_notice_max_bytes(19u) == 0u);
    CHECK(ohacp_notice_ms(168u) == 40u);
    CHECK(ohacp_notice_ms(100u) == 0u); /* not whole frames */
}

int main(void)
{
    test_crc();
    test_vectors();
    test_sizes();
    return ohacp_test_report("proto notice");
}
