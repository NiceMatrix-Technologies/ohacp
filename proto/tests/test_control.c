/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Wire reader/writer, TLV and control headers (spec 1.4, 3.1, 3.2), including vector V3. */
#include "ohacp/ohacp_control.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"
#include "ohacp/ohacp_tlv.h"
#include "ohacp/ohacp_wire.h"
#include "ohacp_test.h"

static void test_wire(void)
{
    uint8_t buf[16];
    ohacp_wr_t w;
    ohacp_rd_t r;
    ohacp_wr_init(&w, buf, 15);
    ohacp_wr_u8(&w, 0xAB);
    ohacp_wr_u16(&w, 0x1234);
    ohacp_wr_u64(&w, 0x0102030405060708ull);
    ohacp_wr_u32(&w, 0xDEADBEEFu);
    CHECK(w.err == 0 && w.pos == 15);
    ohacp_wr_u8(&w, 1);
    CHECK(w.err == 1 && w.pos == 15);

    ohacp_rd_init(&r, buf, 15);
    CHECK(ohacp_rd_u8(&r) == 0xAB);
    CHECK(ohacp_rd_u16(&r) == 0x1234);
    CHECK(ohacp_rd_u64(&r) == 0x0102030405060708ull);
    CHECK(ohacp_rd_u32(&r) == 0xDEADBEEFu);
    CHECK(r.err == 0 && ohacp_rd_remaining(&r) == 0);
    CHECK(ohacp_rd_u16(&r) == 0 && r.err == 1);
    CHECK(ohacp_rd_bytes(&r, 0) == NULL);
}

static void test_tlv_v3(void)
{
    static const uint8_t known_hello[] = {OHACP_TLV_CLIENT_NAME};
    uint8_t msg[32], bad = 0;
    ohacp_req_t q;
    size_t len;

    len = ohacp_test_hex("01 00 35 12 01 01 00 00 10 55 02 aa bb", msg, sizeof msg);
    CHECK(ohacp_req_parse(msg, len, &q) == OHACP_OK);
    CHECK(q.opcode == OHACP_OP_HELLO && q.session == 0 && q.seq == 0x1235 && q.tag == NULL);
    /* HELLO fixed part is 5 bytes; TLVs follow. Non-critical unknown 0x55 is skipped. */
    CHECK(ohacp_tlv_scan(q.body + 5, q.body_len - 5, known_hello, 1, &bad) == OHACP_OK);

    len = ohacp_test_hex("01 00 36 12 01 01 00 00 10 d5 02 aa bb", msg, sizeof msg);
    CHECK(ohacp_req_parse(msg, len, &q) == OHACP_OK);
    CHECK(ohacp_tlv_scan(q.body + 5, q.body_len - 5, known_hello, 1, &bad) == OHACP_E_UNSUPPORTED);
    CHECK(bad == 0xD5);

    /* Rejection response of V3. */
    {
        uint8_t out[8], want[8];
        ohacp_wr_t w;
        ohacp_wr_init(&w, out, sizeof out);
        ohacp_rsp_write_hdr(&w, q.opcode, q.session, q.seq, OHACP_ST_UNSUPPORTED);
        ohacp_wr_u8(&w, bad);
        CHECK_MEM(out, w.pos, want, ohacp_test_hex("01 00 36 12 12 d5", want, sizeof want));
    }

    /* Truncated TLV. */
    CHECK(ohacp_tlv_scan(msg + 9, 3, known_hello, 1, &bad) == OHACP_E_MALFORMED);
}

static void test_tlv_roundtrip(void)
{
    uint8_t buf[32];
    const uint8_t v[3] = {1, 2, 3};
    ohacp_wr_t w;
    ohacp_tlv_t t;
    ohacp_wr_init(&w, buf, sizeof buf);
    ohacp_tlv_put(&w, OHACP_TLV_MODEL, 0, "AB", 2);
    ohacp_tlv_put(&w, OHACP_TLV_ACK_RANGE, 1, v, 3);
    CHECK(w.err == 0 && w.pos == 9);
    CHECK(ohacp_tlv_find(buf, w.pos, OHACP_TLV_ACK_RANGE, &t) == 1);
    CHECK(t.critical == 1 && t.len == 3 && t.val[2] == 3);
    CHECK(ohacp_tlv_find(buf, w.pos, OHACP_TLV_CHIP, &t) == 0);
}

static void test_headers(void)
{
    uint8_t msg[16];
    ohacp_req_t q;
    ohacp_rsp_t s;
    ohacp_evt_t e;
    size_t len;

    len = ohacp_test_hex("21 01 01 00 07 00 00 00 38 68 6c d3", msg, sizeof msg);
    CHECK(ohacp_req_parse(msg, len, &q) == OHACP_OK);
    CHECK(q.session == 1 && q.body_len == 4 && q.tag == msg + 8);
    CHECK(ohacp_req_parse(msg, 7, &q) == OHACP_E_MALFORMED); /* session set but no room for tag */
    CHECK(ohacp_req_parse(msg, 3, &q) == OHACP_E_MALFORMED);
    msg[0] = 0x80;
    CHECK(ohacp_req_parse(msg, len, &q) == OHACP_E_MALFORMED);

    len = ohacp_test_hex("12 00 01 01 00 01 07", msg, sizeof msg);
    CHECK(!ohacp_ctl_is_event(msg, len));
    CHECK(ohacp_rsp_parse(msg, len, &s) == OHACP_OK);
    CHECK(s.opcode == OHACP_OP_AUTH_PROVE && s.seq == 0x0101 && s.status == OHACP_ST_OK);
    CHECK(s.body_len == 2 && s.body[1] == 7);

    len = ohacp_test_hex("87 00 01 00 07", msg, sizeof msg);
    CHECK(ohacp_ctl_is_event(msg, len));
    CHECK(ohacp_evt_parse(msg, len, &e) == OHACP_OK);
    CHECK(e.code == OHACP_EV_BIND_RESULT && e.session == 0 && e.body_len == 3);
    msg[0] = 0xFF;
    CHECK(ohacp_evt_parse(msg, len, &e) == OHACP_E_MALFORMED);
}

int main(void)
{
    test_wire();
    test_tlv_v3();
    test_tlv_roundtrip();
    test_headers();
    return ohacp_test_report("control");
}
