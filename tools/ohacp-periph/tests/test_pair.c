/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Two emulated earbuds (ADR-0017) with a minimal client that binds, authenticates and sends
 * requests: what is kept the same on both, and one recording across role switches (planned,
 * without warning, back and forth), checked on the devices. The whole chain with the phone engine
 * is tested in the App SDK repository.
 */
#include <stdio.h>
#include <string.h>

#include "ohacp/ohacp_auth.h"
#include "ohacp/ohacp_control.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp_dev_priv.h"
#include "ohacp_test.h"
#include "periph_pair.h"

static periph_pair_t pair;
static uint32_t now;
static uint32_t rng = 0x1234567u;
static const uint8_t key[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};

static void rnd(void *user, uint8_t *out, size_t n)
{
    (void)user;
    while (n-- > 0u) {
        rng = rng * 1664525u + 1013904223u;
        *out++ = (uint8_t)(rng >> 24);
    }
}

static void quiet(void *user, const char *line)
{
    (void)user, (void)line;
}

static void run(uint32_t ms)
{
    uint8_t pkt[600];
    uint32_t t;
    for (t = 0; t < ms; t += 10u) {
        now += 10u;
        periph_pair_tick(&pair, now);
        while (periph_tx_next(periph_pair_primary(&pair), pkt, sizeof pkt, periph_pair_clock(&pair, now)) > 0u) {
        }
    }
}

static ohacp_dev_t *dev(unsigned i)
{
    return &pair.ear[i].dev;
}

/* ---- a client in a few lines ---- */

static uint8_t rsp[1100];
static size_t rsp_len;
static ohacp_aes128_t sk;
static uint8_t session;
static uint32_t counter;

static void xfer(const uint8_t *msg, size_t len, uint8_t opcode)
{
    periph_t *p = periph_pair_primary(&pair);
    uint32_t t = periph_pair_clock(&pair, now);
    uint8_t pkt[600];
    ohacp_frag_t f;
    size_t n;
    rsp_len = 0;
    ohacp_frag_init(&f, OHACP_CH_CONTROL, msg, len);
    while ((n = ohacp_frag_next(&f, 2, pkt, 244)) > 0u) {
        periph_rx(p, pkt, n, t);
    }
    while ((n = periph_tx_next(p, pkt, sizeof pkt, t)) > 0u) {
        if ((pkt[0] & 0xF0u) == 0xC0u && pkt[1] == opcode && rsp_len == 0u) {
            memcpy(rsp, pkt + 1, n - 1u);
            rsp_len = n - 1u;
        }
    }
}

/* Status of the response; its body is at rsp_body. */
static const uint8_t *rsp_body;
static uint8_t request(uint8_t op, const uint8_t *body, size_t len)
{
    uint8_t m[300];
    ohacp_rsp_t r;
    ohacp_wr_t w;
    ohacp_wr_init(&w, m, sizeof m);
    ohacp_req_write_hdr(&w, op, session, (uint16_t)++counter);
    ohacp_wr_bytes(&w, body, len);
    if (session != 0u) {
        ohacp_req_tag(&sk, counter, m, w.pos, m + w.pos);
        w.pos += OHACP_REQ_TAG_LEN;
    }
    xfer(m, w.pos, op);
    if (ohacp_rsp_parse(rsp, rsp_len, &r) != 0) {
        return 0xEEu;
    }
    rsp_body = r.body;
    return r.status;
}

static void link_up(void)
{
    session = 0;
    counter = 0;
    periph_link_up(periph_pair_primary(&pair), 247, periph_pair_clock(&pair, now));
}

static void bind(void)
{
    uint8_t body[17];
    link_up();
    memcpy(body, key, 16);
    body[16] = OHACP_PERM_RECORD | OHACP_PERM_STORAGE | OHACP_PERM_CONFIGURE;
    CHECK(request(OHACP_OP_BIND_REQUEST, body, sizeof body) == OHACP_ST_ACCEPTED);
    (void)periph_pair_command(&pair, "accept", now);
}

/* Authenticates with binding 1; 1 on success. */
static int login(void)
{
    uint8_t body[9], ctx[OHACP_AUTH_CTX_LEN], skb[16], mac_d[8];
    link_up();
    body[0] = 1;
    memset(body + 1, 0xC1, 8);
    if (request(OHACP_OP_AUTH_CHALLENGE, body, sizeof body) != OHACP_ST_OK) {
        return 0;
    }
    ohacp_auth_ctx(ctx, 1, body + 1, rsp_body, dev(0)->cfg.device_id);
    ohacp_auth_derive(key, ctx, mac_d, body + 1, skb);
    if (request(OHACP_OP_AUTH_PROVE, body, sizeof body) != OHACP_ST_OK) {
        return 0;
    }
    ohacp_aes128_init(&sk, skb);
    session = rsp_body[0];
    counter = 0;
    return 1;
}

static void setup(uint32_t flash_kib)
{
    periph_cfg_t cfg;
    memset(&cfg, 0, sizeof cfg);
    cfg.spool_bytes = 32768;
    cfg.flash_kib = flash_kib;
    cfg.random = rnd;
    cfg.log = quiet;
    if (now == 0u) {
        now = ohacp_test_clock(5000);
    }
    periph_pair_close(&pair);
    CHECK(periph_pair_init(&pair, &cfg, now) == 0);
    run(100);
}

#if OHACP_DEV_SPOOL /* the capture policy needs a retention store */
/* Every call recorded into this retention by the earphone itself. */
static void policy(uint8_t on, uint8_t retention)
{
    const uint8_t body[] = {on, retention, 1, 1, OHACP_LAYOUT_DUAL, OHACP_CODEC_IMA_ADPCM,
                            OHACP_RATE_8000, OHACP_DUR_20MS, 0, 0};
    CHECK(request(OHACP_OP_SET_CAPTURE_POLICY, body, on ? sizeof body : 1u) == OHACP_ST_OK);
}

static void hang_up_phone_link(void)
{
    periph_link_down(periph_pair_primary(&pair), periph_pair_clock(&pair, now));
}
#endif

/* ---- what both earbuds keep the same ---- */

static int same_bindings(void)
{
    return memcmp(dev(0)->bindings, dev(1)->bindings, sizeof dev(0)->bindings) == 0 &&
           memcmp(pair.ear[0].bindings, pair.ear[1].bindings, sizeof pair.ear[0].bindings) == 0;
}

#if OHACP_DEV_SPOOL
static void test_sync(void)
{
    uint8_t id = 1, noise[3] = {OHACP_LISTEN_ANC, 2, 0};
    setup(0);
    CHECK(dev(0)->tws.peer && dev(1)->tws.peer);
    CHECK(dev(0)->tws.role == OHACP_TWS_PRIMARY && dev(1)->tws.role == OHACP_TWS_SECONDARY);
    pair.busy = 3; /* the link takes the message only after some tries */
    bind();
    CHECK(dev(0)->bindings[0].used && !dev(1)->bindings[0].used);
    run(200);
    CHECK(dev(1)->bindings[0].used && same_bindings());
    CHECK(login());
    policy(1, OHACP_RETAIN_SPOOL);
    CHECK(request(OHACP_OP_SET_NOISE_CONTROL, noise, sizeof noise) == OHACP_ST_OK);
    run(200);
    CHECK(dev(1)->rec.policy_on && dev(1)->rec.policy.retention == OHACP_RETAIN_SPOOL);
    CHECK(dev(1)->noise.st.listen == OHACP_LISTEN_ANC && dev(1)->noise.st.level == 2u && pair.ear[1].level == 2u);
    CHECK(request(OHACP_OP_SET_SETTING, (const uint8_t *)"\x0A\x03New", 5) == OHACP_ST_OK);
    run(200);
    CHECK(pair.ear[1].own_len[OHACP_SET_NAME] == 3u && memcmp(pair.ear[1].own[OHACP_SET_NAME], "New", 3) == 0);
    /* the wearer switches the secondary's mode: the primary follows */
    periph_listen(&pair.ear[1], OHACP_LISTEN_TRANSPARENCY);
    run(200);
    CHECK(dev(0)->noise.st.listen == OHACP_LISTEN_TRANSPARENCY && pair.ear[0].listen == OHACP_LISTEN_TRANSPARENCY);
    /* the client can log in to either earbud */
    periph_pair_switch(&pair, 100, now);
    run(300);
    CHECK(pair.primary == 1u && pair.dropped && dev(1)->tws.role == OHACP_TWS_PRIMARY);
    CHECK(!dev(0)->connected);
    periph_link_up(&pair.ear[0], 247, now); /* a secondary serves nobody */
    CHECK(!dev(0)->connected);
    CHECK(login());
    CHECK(request(OHACP_OP_UNBIND, &id, 1) == OHACP_ST_OK);
    run(200);
    CHECK(!dev(0)->bindings[0].used && !dev(1)->bindings[0].used && same_bindings());
}

static void test_changes_while_apart(void)
{
    setup(0);
    bind();
    run(200);
    CHECK(login());
    policy(1, OHACP_RETAIN_SPOOL);
    run(200);
    /* apart: the left one is reset to factory settings, the right one keeps everything */
    periph_pair_link(&pair, 0, now);
    ohacp_dev_factory_reset(dev(0));
    run(500);
    CHECK(!dev(0)->bindings[0].used && dev(1)->bindings[0].used && dev(1)->rec.policy_on);
    periph_pair_link(&pair, 1, now);
    run(200);
    CHECK(!dev(1)->bindings[0].used && !dev(1)->rec.policy_on && same_bindings());
    /* a setting changed on one of them alone */
    periph_pair_link(&pair, 0, now);
    (void)periph_command(&pair.ear[1], "latency on", now);
    run(100);
    CHECK(pair.ear[1].own[OHACP_SET_LOW_LATENCY][0] == 1u && pair.ear[0].own[OHACP_SET_LOW_LATENCY][0] == 0u);
    periph_pair_link(&pair, 1, now);
    run(200);
    CHECK(pair.ear[0].own[OHACP_SET_LOW_LATENCY][0] == 1u);
    /* a later binding on the right one alone wins over the reset, also after a restart */
    periph_pair_switch(&pair, 100, now);
    run(300);
    periph_pair_link(&pair, 0, now);
    bind();
    run(200);
    CHECK(dev(1)->bindings[0].used && !dev(0)->bindings[0].used);
    periph_pair_link(&pair, 1, now);
    run(200);
    CHECK(dev(0)->bindings[0].used && same_bindings());
    /* an earbud of another pair changes nothing */
    periph_pair_link(&pair, 0, now);
    dev(0)->cfg.device_id[0] ^= 1u;
    ohacp_dev_factory_reset(dev(0));
    periph_pair_link(&pair, 1, now);
    run(500);
    CHECK(dev(1)->bindings[0].used && !dev(0)->tws.peer && !dev(1)->tws.peer);
}

#endif

/* A key that cannot be stored on the other earbud is offered again at the next connection. */
static void test_store_failure(void)
{
    setup(0);
    pair.ear[1].cfg.state_path = "/nonexistent/dir/state"; /* every write fails */
    bind();
    run(200);
    CHECK(!dev(1)->bindings[0].used);
    pair.ear[1].cfg.state_path = NULL;
    periph_pair_link(&pair, 0, now);
    periph_pair_link(&pair, 1, now);
    run(200);
    CHECK(dev(1)->bindings[0].used && same_bindings());
}

/* LIVE: nothing is kept on the earbuds, the recording goes on all the same. */
static void test_live(void)
{
    const uint8_t start[] = {OHACP_RETAIN_LIVE, 1, 1, OHACP_LAYOUT_DUAL, OHACP_CODEC_IMA_ADPCM,
                             OHACP_RATE_8000, OHACP_DUR_20MS, 0, 0};
    uint32_t id, first, begun, end;
    unsigned i;
    setup(0);
    bind();
    run(200);
    CHECK(login());
    (void)periph_pair_command(&pair, "call in", now);
    (void)periph_pair_command(&pair, "answer", now);
    CHECK(request(OHACP_OP_START_RECORDING, start, sizeof start) == OHACP_ST_OK);
    id = dev(0)->rec.id;
    begun = now;
    run(2000);
    for (i = 0; i < 4u; i++) { /* to and fro */
        unsigned to = 1u - pair.primary;
        int32_t off;
        periph_pair_switch(&pair, 150, now);
        run(2000);
        first = dev(to)->rec.cap.first_seq[0];
        end = dev(1u - to)->rec.tracks[0].cap_seq;
        CHECK(pair.primary == to && dev(to)->rec.capturing && !dev(1u - to)->rec.capturing);
        CHECK(dev(to)->rec.id == id && dev(to)->rec.cap.reason == OHACP_SEGSTART_TWS_SWITCH);
        CHECK(dev(to)->rec.cap.number == i + 1u && first > end);
        /* frames, captured or missed, add up to the time that passed: within one per switch */
        off = (int32_t)(dev(to)->rec.tracks[0].cap_seq * 20u - (now - begun));
        CHECK(off >= -20 * (int32_t)(i + 2u) && off <= 20 * (int32_t)(i + 1u));
    }
    (void)periph_pair_command(&pair, "hangup", now);
    run(200);
    CHECK(dev(0)->rec.state == OHACP_RECSTATE_STOPPED && dev(1)->rec.state == OHACP_RECSTATE_STOPPED);
}

#if OHACP_DEV_SPOOL
/* ---- one recording on both earbuds ---- */

static const ohacp_dev_sseg_t *seg(unsigned i, unsigned n)
{
    const ohacp_dev_rec_t *r = &dev(i)->rec;
    unsigned k;
    for (k = 0; k < OHACP_DEV_SREC_N; k++) {
        const ohacp_dev_srec_t *e = &r->srec[k];
        if (e->used && e->id != 0u && n < e->nsegs) {
            return &e->segs[(e->seg_head + n) % OHACP_DEV_SSEG_N];
        }
    }
    return NULL;
}

/* When the first frame of a segment was captured, on the test's clock (ms). */
static uint32_t start_ms(unsigned i, const ohacp_dev_sseg_t *g)
{
    return (uint32_t)(g->seg.anchor_us[0] / 1000u) - pair.skew[i];
}

/* Frame numbers follow the clock: from a to b as many frames as time passed. At each switch the
 * last, unfinished frame is lost and the gap is rounded, so up to one frame early; `late` ms at most
 * the other way (the margin of a switch without warning). */
static void check_timeline(unsigned ia, const ohacp_dev_sseg_t *a, unsigned ib, const ohacp_dev_sseg_t *b,
                           unsigned switches, uint32_t late)
{
    int32_t frames = (int32_t)(b->seg.first_seq[0] - a->seg.first_seq[0]) * 20;
    int32_t off = frames - (int32_t)(start_ms(ib, b) - start_ms(ia, a));
    CHECK(off >= -20 * (int32_t)switches && off <= (int32_t)late);
    if (off < -20 * (int32_t)switches || off > (int32_t)late) {
        printf("  timeline off by %ld ms\n", (long)off);
    }
}

static void test_planned_switch(uint8_t retention)
{
    const ohacp_dev_sseg_t *a, *b, *c;
    uint32_t id, access;
    setup(1024);
    bind();
    run(200);
    CHECK(login());
    policy(1, retention);
    run(200);
    (void)periph_pair_command(&pair, "call in", now);
    (void)periph_pair_command(&pair, "answer", now);
    run(2000);
    id = dev(0)->rec.id;
    CHECK(dev(0)->rec.capturing && id != 0u && (id & 0x80000000u) == 0u);
    CHECK(dev(1)->rec.id == id && !dev(1)->rec.capturing && dev(1)->rec.rslot == OHACP_DEV_NO_SLOT);
    /* to the right earbud, 150 ms without call audio */
    periph_pair_switch(&pair, 150, now);
    run(2000);
    CHECK(pair.primary == 1u && dev(1)->rec.capturing && !dev(0)->rec.capturing);
    CHECK(dev(1)->rec.id == id && dev(1)->rec.retention == retention && dev(1)->rec.by_policy);
    a = seg(0, 0);
    b = seg(1, 0);
    CHECK(a != NULL && b != NULL);
    if (a == NULL || b == NULL) {
        return;
    }
    CHECK(a->ended && a->end_reason == OHACP_SEGEND_TWS_SWITCH && b->seg.reason == OHACP_SEGSTART_TWS_SWITCH);
    CHECK(b->seg.number == a->seg.number + 1u && b->seg.first_seq[0] > a->end_seq[0]);
    CHECK(b->seg.first_seq[0] == b->seg.first_seq[1]);
    check_timeline(0, a, 1, b, 1, 20);
    access = dev(0)->rec.srec[dev(0)->rec.rslot].access;
    CHECK(access == 1u && dev(1)->rec.srec[dev(1)->rec.rslot].access == access);
    CHECK(ohacp_dev_clock_start(&dev(1)->rec.srec[dev(1)->rec.rslot]) == ohacp_dev_clock_start(&dev(0)->rec.srec[dev(0)->rec.rslot]));
    /* and back: the left earbud adds to its own part */
    periph_pair_switch(&pair, 150, now);
    run(2000);
    c = seg(0, 1);
    CHECK(pair.primary == 0u && dev(0)->rec.capturing && c != NULL && c->seg.number == b->seg.number + 1u);
    if (c == NULL) {
        return;
    }
    CHECK(c->seg.first_seq[0] > b->end_seq[0]);
    check_timeline(0, a, 0, c, 2, 40);
    /* the call ends: both parts are closed, nothing records any more */
    (void)periph_pair_command(&pair, "hangup", now);
    run(1000);
    CHECK(dev(0)->rec.state == OHACP_RECSTATE_STOPPED && dev(1)->rec.state == OHACP_RECSTATE_STOPPED);
    CHECK(dev(0)->rec.rslot == OHACP_DEV_NO_SLOT && dev(1)->rec.rslot == OHACP_DEV_NO_SLOT);
    /* the next call is a new recording, on one earbud only */
    (void)periph_pair_command(&pair, "call in", now);
    (void)periph_pair_command(&pair, "answer", now);
    run(500);
    CHECK(dev(0)->rec.capturing && dev(0)->rec.id != id && !dev(1)->rec.capturing);
    (void)periph_pair_command(&pair, "hangup", now);
    run(200);
}

static void test_lost_without_warning(void)
{
    const ohacp_dev_sseg_t *b, *a;
    uint32_t id, before;
    setup(1024);
    bind();
    run(200);
    CHECK(login());
    policy(1, OHACP_RETAIN_ARCHIVE);
    run(200);
    hang_up_phone_link();
    (void)periph_pair_command(&pair, "call in", now);
    (void)periph_pair_command(&pair, "answer", now);
    run(5430); /* somewhere between two state messages */
    id = dev(0)->rec.id;
    a = seg(0, 0);
    before = dev(0)->rec.tracks[0].cap_seq;
    periph_pair_lose(&pair, 3000, now);
    run(4000);
    CHECK(pair.primary == 1u && dev(1)->rec.capturing && dev(1)->rec.id == id);
    b = seg(1, 0);
    CHECK(b != NULL && b->seg.first_seq[0] >= before && b->seg.reason == OHACP_SEGSTART_TWS_SWITCH);
    if (b != NULL && a != NULL) {
        check_timeline(0, a, 1, b, 1, 540);
    }
    /* the lost earbud is back during the call: its part was closed by the power loss */
    periph_pair_return(&pair, now);
    run(1500);
    CHECK(dev(0)->tws.role == OHACP_TWS_SECONDARY && dev(0)->rec.id == id && !dev(0)->rec.capturing);
    /* the call returns to it: nothing can be added to a closed part, so a new recording starts */
    periph_pair_switch(&pair, 150, now);
    run(1500);
    CHECK(pair.primary == 0u && dev(0)->rec.capturing && dev(0)->rec.id != id);
    CHECK(dev(1)->rec.id == dev(0)->rec.id); /* the right earbud follows the new one */
    (void)periph_pair_command(&pair, "hangup", now);
    run(1000);
    CHECK(dev(0)->rec.state == OHACP_RECSTATE_STOPPED && dev(1)->rec.state == OHACP_RECSTATE_STOPPED);
}

/* The last state message was slow, and the call is on the other earbud at once: the new segment still
 * starts after every frame the lost earbud had captured, no number is used twice. */
static void test_numbers_never_repeat(void)
{
    const ohacp_dev_sseg_t *b;
    uint32_t before;
    unsigned i;
    for (i = 0; i < 10u; i++) {
        setup(0);
        bind();
        run(200);
        CHECK(login());
        policy(1, OHACP_RETAIN_SPOOL);
        run(200);
        pair.latency_ms = 400;
        (void)periph_pair_command(&pair, "call in", now);
        (void)periph_pair_command(&pair, "answer", now);
        run(3000u + 110u * i);
        before = dev(0)->rec.tracks[0].cap_seq;
        periph_pair_lose(&pair, 10, now);
        run(300);
        b = seg(1, 0);
        CHECK(b != NULL && b->seg.first_seq[0] >= before && b->seg.first_seq[0] - before <= 50u);
    }
}

/* The new primary does not get the call back: the recording ends after 30 s. */
static void test_call_does_not_come(void)
{
    setup(0);
    bind();
    run(200);
    CHECK(login());
    policy(1, OHACP_RETAIN_SPOOL);
    run(200);
    (void)periph_pair_command(&pair, "call in", now);
    (void)periph_pair_command(&pair, "answer", now);
    run(1000);
    periph_pair_lose(&pair, 3600000, now);
    run(29000);
    CHECK(dev(1)->rec.state == OHACP_RECSTATE_ARMED && !dev(1)->rec.capturing);
    run(2000);
    CHECK(dev(1)->rec.state == OHACP_RECSTATE_STOPPED);
}

#endif /* OHACP_DEV_SPOOL */

/* Recording 1:1 as before when nothing is recorded, and no state messages without need. */
static void test_quiet(void)
{
    unsigned sent;
    setup(0);
    run(2000);
    sent = pair.sent;
    run(60000);
    CHECK(pair.sent == sent);
    periph_pair_switch(&pair, 100, now);
    run(1000);
    CHECK(pair.primary == 1u && pair.sent - sent <= 6u);
    CHECK(pair.largest <= OHACP_DEV_TWS_MSG_MAX);
}

int main(void)
{
    test_store_failure();
    test_quiet();
    test_live();
#if OHACP_DEV_SPOOL
    test_sync();
    test_changes_while_apart();
    test_planned_switch(OHACP_RETAIN_SPOOL);
    test_planned_switch(OHACP_RETAIN_ARCHIVE);
    test_lost_without_warning();
    test_numbers_never_repeat();
    test_call_does_not_come();
#endif
    periph_pair_close(&pair);
    return ohacp_test_report("periph_pair");
}
