/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Device core negative paths with raw messages: version, TLVs, rate limit, binding, lockout,
 * request authentication, replay, unbind, session limits, queue overflow, interleaved TAGs. */
#include <string.h>

#include "dev_harness.h"
#include "ohacp/ohacp_auth.h"
#include "ohacp/ohacp_control.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"
#include "ohacp_test.h"

static hx_msg_t m[HX_MSGS];
static uint16_t useq = 0x100;

typedef struct {
    uint8_t id;
    uint32_t counter;
    ohacp_aes128_t sk;
} sess_t;

/* Sends an unauthenticated request; returns the number of device messages received. */
static size_t unauth(uint8_t op, const uint8_t *body, size_t len)
{
    uint8_t buf[300];
    ohacp_wr_t w;
    ohacp_wr_init(&w, buf, sizeof buf);
    ohacp_req_write_hdr(&w, op, 0, useq++);
    ohacp_wr_bytes(&w, body, len);
    hx_send(buf, w.pos, 3);
    return hx_recv(m, HX_MSGS);
}

static size_t authed(sess_t *s, uint8_t op, const uint8_t *body, size_t len, int corrupt)
{
    uint8_t buf[300];
    ohacp_wr_t w;
    s->counter++;
    ohacp_wr_init(&w, buf, sizeof buf);
    ohacp_req_write_hdr(&w, op, s->id, (uint16_t)s->counter);
    ohacp_wr_bytes(&w, body, len);
    ohacp_req_tag(&s->sk, s->counter, buf, w.pos, buf + w.pos);
    buf[w.pos] ^= (uint8_t)corrupt;
    hx_send(buf, w.pos + 4u, 9);
    return hx_recv(m, HX_MSGS);
}

/* Finds the response to opcode among n messages; returns 1 if found. */
static int find_rsp(size_t n, uint8_t op, ohacp_rsp_t *r)
{
    size_t i;
    for (i = 0; i < n; i++) {
        if (!ohacp_ctl_is_event(m[i].data, m[i].len) &&
            ohacp_rsp_parse(m[i].data, m[i].len, r) == OHACP_OK && r->opcode == op) {
            return 1;
        }
    }
    return 0;
}

static uint8_t status(size_t i)
{
    ohacp_rsp_t r;
    return ohacp_rsp_parse(m[i].data, m[i].len, &r) == OHACP_OK ? r.status : 0xEE;
}

static uint8_t bind(const uint8_t key[16], uint8_t perms)
{
    uint8_t body[17];
    ohacp_evt_t e;
    memcpy(body, key, 16);
    body[16] = perms;
    CHECK(unauth(OHACP_OP_BIND_REQUEST, body, sizeof body) == 1 && status(0) == OHACP_ST_ACCEPTED);
    ohacp_dev_bind_confirm(&hx_dev, 1);
    CHECK(hx_recv(m, HX_MSGS) == 1 && ohacp_evt_parse(m[0].data, m[0].len, &e) == OHACP_OK);
    CHECK(e.code == OHACP_EV_BIND_RESULT && e.body[1] == OHACP_ST_OK);
    return e.body[0];
}

/* Full challenge / prove; returns the response status of AUTH_PROVE. */
static uint8_t auth(uint8_t binding_id, const uint8_t key[16], sess_t *s)
{
    uint8_t body[9], ctx[OHACP_AUTH_CTX_LEN], mac_d[8], sk[16];
    ohacp_rsp_t r;
    body[0] = binding_id;
    memcpy(body + 1, "\xc0\xc1\xc2\xc3\xc4\xc5\xc6\xc7", 8);
    CHECK(unauth(OHACP_OP_AUTH_CHALLENGE, body, sizeof body) == 1 && status(0) == OHACP_ST_OK);
    CHECK(ohacp_rsp_parse(m[0].data, m[0].len, &r) == OHACP_OK && r.body_len == 16);
    ohacp_auth_ctx(ctx, binding_id, body + 1, r.body, hx_dev.cfg.device_id);
    ohacp_auth_derive(key, ctx, mac_d, body + 1, sk);
    if (!find_rsp(unauth(OHACP_OP_AUTH_PROVE, body, sizeof body), OHACP_OP_AUTH_PROVE, &r)) {
        return 0xEE;
    }
    if (r.status == OHACP_ST_OK) {
        s->id = r.body[0];
        s->counter = 0;
        ohacp_aes128_init(&s->sk, sk);
    }
    return r.status;
}

static int has_event(size_t n, uint8_t code, uint8_t b0, uint8_t b1)
{
    ohacp_evt_t e;
    size_t i;
    for (i = 0; i < n; i++) {
        if (ohacp_evt_parse(m[i].data, m[i].len, &e) == OHACP_OK && e.code == code &&
            e.body_len >= 2 && e.body[0] == b0 && e.body[1] == b1) {
            return 1;
        }
    }
    return 0;
}

static void test_hello_and_tlvs(void)
{
    uint8_t h[8] = {2, 3, 0, 0x00, 0x04, 0, 0, 0};
    ohacp_rsp_t r;
    CHECK(unauth(OHACP_OP_HELLO, h, 5) == 1 && status(0) == OHACP_ST_UNSUPPORTED_VERSION);
    CHECK(ohacp_rsp_parse(m[0].data, m[0].len, &r) == OHACP_OK && r.body_len == 2 && r.body[0] == 1);
    h[0] = 1, h[1] = 1, h[4] = 0x02; /* client_rx_max 512 < 1024 */
    CHECK(unauth(OHACP_OP_HELLO, h, 5) == 1 && status(0) == OHACP_ST_INVALID_PARAM);
    h[4] = 0x04, h[5] = 0xC5, h[6] = 0; /* unknown critical TLV */
    CHECK(unauth(OHACP_OP_HELLO, h, 7) == 1 && status(0) == OHACP_ST_UNSUPPORTED);
    CHECK(ohacp_rsp_parse(m[0].data, m[0].len, &r) == OHACP_OK);
    CHECK(r.body_len == 1 && r.body[0] == 0xC5);
    h[5] = 0x45; /* unknown, not critical: skipped */
    CHECK(unauth(OHACP_OP_HELLO, h, 7) == 1 && status(0) == OHACP_ST_OK);
    CHECK(unauth(OHACP_OP_HELLO, h, 4) == 1 && status(0) == OHACP_ST_INVALID_PARAM);
    hx_send((const uint8_t *)"\x01\x00\x01", 3, 3); /* no complete header: no answer */
    CHECK(hx_recv(m, HX_MSGS) == 0);
    CHECK(unauth(OHACP_OP_GET_STATUS, NULL, 0) == 1 && status(0) == OHACP_ST_NOT_AUTHENTICATED);
    CHECK(unauth(0x62, NULL, 0) == 1 && status(0) == OHACP_ST_UNKNOWN_OPCODE); /* spec 3.9 */
    hx_now += 1000;
}

static void test_rate_limit(void)
{
    uint8_t page = 0;
    int i;
    hx_now += 1000;
    for (i = 0; i < 10; i++) {
        CHECK(unauth(OHACP_OP_GET_CAPABILITIES, &page, 1) == 1 && status(0) == OHACP_ST_OK);
    }
    CHECK(unauth(OHACP_OP_GET_CAPABILITIES, &page, 1) == 1 && status(0) == OHACP_ST_BUSY);
    hx_now += 1000;
    CHECK(unauth(OHACP_OP_GET_CAPABILITIES, &page, 1) == 1 && status(0) == OHACP_ST_OK);
}

static void test_binding(void)
{
    uint8_t body[17] = {0}, key[16];
    unsigned i;
    hx_now += 1000;
    body[16] = OHACP_PERM_RECORD;
    CHECK(unauth(OHACP_OP_BIND_REQUEST, body, 17) == 1 && status(0) == OHACP_ST_ACCEPTED);
    CHECK(unauth(OHACP_OP_BIND_REQUEST, body, 17) == 1 && status(0) == OHACP_ST_BUSY);
    hx_now += 30000; /* nobody confirms */
    ohacp_dev_poll(&hx_dev);
    CHECK(hx_recv(m, HX_MSGS) == 1 && has_event(1, OHACP_EV_BIND_RESULT, 0, OHACP_ST_BIND_REJECTED));
    CHECK(hx_prompt == 0);
    CHECK(unauth(OHACP_OP_BIND_REQUEST, body, 17) == 1 && status(0) == OHACP_ST_ACCEPTED);
    ohacp_dev_bind_confirm(&hx_dev, 0);
    CHECK(hx_recv(m, HX_MSGS) == 1 && has_event(1, OHACP_EV_BIND_RESULT, 0, OHACP_ST_BIND_REJECTED));
    hx_store_fail = 1;
    CHECK(unauth(OHACP_OP_BIND_REQUEST, body, 17) == 1 && status(0) == OHACP_ST_ACCEPTED);
    ohacp_dev_bind_confirm(&hx_dev, 1);
    CHECK(hx_recv(m, HX_MSGS) == 1 && has_event(1, OHACP_EV_BIND_RESULT, 0, OHACP_ST_INTERNAL_ERROR));
    hx_store_fail = 0;
    hx_now += 1000;
    for (i = 0; i < OHACP_CFG_BIND_SLOTS; i++) {
        memset(key, (int)i, sizeof key);
        CHECK(bind(key, OHACP_PERM_RECORD) == i + 1u);
    }
    hx_now += 1000;
    CHECK(unauth(OHACP_OP_BIND_REQUEST, body, 17) == 1 && status(0) == OHACP_ST_NO_BINDING_SLOT);
    ohacp_dev_factory_reset(&hx_dev);
    CHECK(unauth(OHACP_OP_BIND_REQUEST, body, 17) == 1 && status(0) == OHACP_ST_ACCEPTED);
    ohacp_dev_bind_confirm(&hx_dev, 1);
    CHECK(hx_recv(m, HX_MSGS) == 1 && has_event(1, OHACP_EV_BIND_RESULT, 1, OHACP_ST_OK));
}

static void test_auth(void)
{
    uint8_t key[16], wrong[16], body[9] = {7};
    sess_t s, s2, s3;
    int i;
    hx_now += 2000;
    memset(key, 0x11, sizeof key);
    memset(wrong, 0x22, sizeof wrong);
    CHECK(bind(key, OHACP_PERM_RECORD | OHACP_PERM_STORAGE) == 1);
    CHECK(unauth(OHACP_OP_AUTH_PROVE, body, 9) == 1 && status(0) == OHACP_ST_BAD_STATE);
    CHECK(auth(7, key, &s) == OHACP_ST_AUTH_FAILED); /* unknown binding: same answer */
    hx_now += 1000;
    for (i = 0; i < 4; i++) {
        CHECK(auth(1, wrong, &s) == OHACP_ST_AUTH_FAILED);
    }
    hx_now += 1000;
    CHECK(unauth(OHACP_OP_AUTH_CHALLENGE, body, 9) == 1 && status(0) == OHACP_ST_BUSY); /* locked */
    hx_now += 30000;
    ohacp_dev_poll(&hx_dev);
    CHECK(auth(1, key, &s) == OHACP_ST_OK && s.id != 0u);

    /* Request authentication: good, replayed, corrupted three times. */
    CHECK(authed(&s, OHACP_OP_GET_STATUS, NULL, 0, 0) == 1 && status(0) == OHACP_ST_OK);
    s.counter--;
    CHECK(authed(&s, OHACP_OP_GET_STATUS, NULL, 0, 0) == 1 && status(0) == OHACP_ST_AUTH_FAILED);
    CHECK(authed(&s, OHACP_OP_GET_STATUS, NULL, 0, 1) == 1 && status(0) == OHACP_ST_AUTH_FAILED);
    CHECK(authed(&s, OHACP_OP_GET_STATUS, NULL, 0, 1) == 2);
    CHECK(has_event(2, OHACP_EV_SESSION_ENDED, s.id, OHACP_SESSEND_AUTH_FAILURES));
    CHECK(authed(&s, OHACP_OP_GET_STATUS, NULL, 0, 0) == 1 &&
          status(0) == OHACP_ST_NOT_AUTHENTICATED);

    /* A second session for the same binding replaces the first. */
    hx_now += 1000;
    CHECK(auth(1, key, &s) == OHACP_ST_OK);
    CHECK(auth(1, key, &s2) == OHACP_ST_OK && s2.id != s.id);
    CHECK(authed(&s, OHACP_OP_GET_STATUS, NULL, 0, 0) == 1 &&
          status(0) == OHACP_ST_NOT_AUTHENTICATED);

    /* Session limit, then unbind rules. */
    hx_now += 1000;
    memset(wrong, 0x33, sizeof wrong);
    CHECK(bind(wrong, OHACP_PERM_ADMIN) == 2);
    CHECK(auth(2, wrong, &s3) == OHACP_ST_OK);
    memset(key + 8, 0x44, 8);
    CHECK(bind(key, 0) == 3);
    CHECK(auth(3, key, &s) == OHACP_ST_NO_RESOURCES);
    body[0] = 2;
    CHECK(authed(&s2, OHACP_OP_UNBIND, body, 1, 0) == 1 && status(0) == OHACP_ST_NOT_PERMITTED);
    body[0] = 9; /* the same without ADMIN: does not tell which bindings exist */
    CHECK(authed(&s2, OHACP_OP_UNBIND, body, 1, 0) == 1 && status(0) == OHACP_ST_NOT_PERMITTED);
    CHECK(authed(&s2, OHACP_OP_FETCH_CANCEL, body, 1, 0) == 1 && status(0) == OHACP_ST_NOT_FOUND);
    CHECK(authed(&s3, OHACP_OP_FETCH_CANCEL, body, 1, 0) == 1 && status(0) == OHACP_ST_NOT_PERMITTED);
    CHECK(authed(&s2, OHACP_OP_VENDOR, body, 2, 0) == 1 && status(0) == OHACP_ST_UNKNOWN_OPCODE); /* spec 3.8 */
    CHECK(authed(&s3, OHACP_OP_UNBIND, body, 1, 0) == 1 && status(0) == OHACP_ST_NOT_FOUND);
    body[0] = 1;
    CHECK(authed(&s3, OHACP_OP_UNBIND, body, 1, 0) == 2 && status(0) == OHACP_ST_OK);
    CHECK(has_event(2, OHACP_EV_SESSION_ENDED, s2.id, OHACP_SESSEND_UNBOUND));
    body[0] = 2;
    CHECK(authed(&s3, OHACP_OP_UNBIND, body, 1, 0) == 2);
    CHECK(has_event(2, OHACP_EV_SESSION_ENDED, s3.id, OHACP_SESSEND_UNBOUND));
}

/* A key that cannot be erased: UNBIND fails and changes nothing, or an unused record replaces
 * it. Either way an answer of OK means the key does not work after a reboot. */
static void test_unbind_storage_failure(void)
{
    uint8_t key[16], id = 1;
    sess_t s;
    memset(key, 0x55, sizeof key);
    CHECK(bind(key, OHACP_PERM_RECORD) == 1);
    CHECK(auth(1, key, &s) == OHACP_ST_OK);
    hx_store_fail = 1;
    CHECK(authed(&s, OHACP_OP_UNBIND, &id, 1, 0) == 1 && status(0) == OHACP_ST_INTERNAL_ERROR);
    CHECK(authed(&s, OHACP_OP_GET_STATUS, NULL, 0, 0) == 1 && status(0) == OHACP_ST_OK);
    hx_store_fail = 2;
    CHECK(authed(&s, OHACP_OP_UNBIND, &id, 1, 0) == 2 && status(0) == OHACP_ST_OK);
    hx_store_fail = 0;
    hx_reboot();
    hx_connect(247);
    CHECK(auth(1, key, &s) == OHACP_ST_AUTH_FAILED);
    hx_now += 1000;
    CHECK(bind(key, OHACP_PERM_RECORD) == 1);
    hx_store_fail = 1;
    CHECK(ohacp_dev_factory_reset(&hx_dev) != 0);
    hx_store_fail = 0;
    CHECK(ohacp_dev_factory_reset(&hx_dev) == 0);
    hx_reboot();
    hx_connect(247);
    CHECK(auth(1, key, &s) == OHACP_ST_AUTH_FAILED);
}

static void test_queue_and_tags(void)
{
    uint8_t buf[2][64], page = 0;
    ohacp_frag_t f[2];
    uint8_t pkt[32];
    size_t n, i, got;
    ohacp_wr_t w;
    hx_now += 2000;
    /* Many requests without draining TX: the queue fills, nothing breaks, answers stay whole. */
    for (i = 0; i < 30; i++) {
        hx_now += 100; /* stay under the unauthenticated rate limit */
        ohacp_wr_init(&w, buf[0], sizeof buf[0]);
        ohacp_req_write_hdr(&w, OHACP_OP_GET_CAPABILITIES, 0, useq++);
        ohacp_wr_u8(&w, page);
        hx_send(buf[0], w.pos, 3);
    }
    got = hx_recv(m, HX_MSGS);
    CHECK(got >= 1 && got < 30);
    for (i = 0; i < got; i++) {
        CHECK(status(i) == OHACP_ST_OK);
    }
    /* Two clients interleave fragments at MTU 23 (TAG 4 and TAG 6). */
    hx_now += 2000;
    for (i = 0; i < 2; i++) {
        uint8_t h[] = {1, 1, 0, 0x00, 0x04, 0x01, 18};
        ohacp_wr_init(&w, buf[i], sizeof buf[i]);
        ohacp_req_write_hdr(&w, OHACP_OP_HELLO, 0, (uint16_t)(0x700 + i));
        ohacp_wr_bytes(&w, h, sizeof h);
        ohacp_wr_bytes(&w, "client-name-012345", 18);
        ohacp_frag_init(&f[i], OHACP_CH_CONTROL, buf[i], w.pos);
    }
    do {
        n = 0;
        for (i = 0; i < 2; i++) {
            size_t k = ohacp_frag_next(&f[i], (uint8_t)(4u + 2u * i), pkt, 20);
            if (k > 0u) {
                ohacp_dev_on_rx(&hx_dev, pkt, k);
                n++;
            }
        }
    } while (n > 0u);
    CHECK(hx_recv(m, HX_MSGS) == 2 && status(0) == OHACP_ST_OK && status(1) == OHACP_ST_OK);
}

int main(void)
{
    hx_reset();
    hx_connect(23);
    test_hello_and_tlvs();
    test_rate_limit();
    test_binding();
    hx_reset();
    hx_connect(247);
    test_auth();
    hx_reset();
    hx_connect(247);
    test_unbind_storage_failure();
    hx_reset();
    hx_connect(247);
    test_queue_and_tags();
    return ohacp_test_report("firmware_dev_security");
}
