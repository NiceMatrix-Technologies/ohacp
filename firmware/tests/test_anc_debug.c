/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* ANC debugging on the device core (spec 3.13): what a measurement records and plays, sample by
 * sample; what stops it; what may be loaded. The low-latency path runs at 48 kHz, 48 samples per ms. */
#include <string.h>

#include "dev_harness.h"
#include "ohacp_dev_priv.h"
#include "ohacp/ohacp_anc_block.h"
#include "ohacp/ohacp_msg_anc.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_sweep.h"
#include "ohacp_test.h"

#define D (&hx_dev)
#define MAX_S 48000u /* one second */

static ohacp_anc_params_t built_in[2];
static int16_t in_ref[MAX_S], in_err[MAX_S], played[MAX_S]; /* from the first sample of a measurement on */
static uint32_t nsamples, noise = 7u;
static hx_msg_t msgs[HX_MSGS];
static size_t nmsgs;
static uint16_t seq;

/* A gain of num / 2^29 in the feedforward path. */
static ohacp_anc_params_t gain(int32_t num, int16_t limit)
{
    ohacp_anc_params_t p;
    memset(&p, 0, sizeof p);
    p.nff = 1;
    p.ff[0].b0 = num;
    p.ff_gain = 32767;
    p.out_limit = limit;
    return p;
}

static void setup(void)
{
    ohacp_dev_session_t *s = &D->sessions[0];
    built_in[0] = gain(1 << 28, 30000); /* half */
    built_in[1] = gain(1 << 27, 30000); /* a quarter */
    hx_anc_params = built_in;
    hx_anc_count = 2;
    hx_no_noise_hook = 1;
    hx_flash_sectors = HX_FLASH_SECTORS;
    hx_features = OHACP_FEAT_CALL_MIX | OHACP_FEAT_SPOOL | OHACP_FEAT_OFFLINE | OHACP_FEAT_AUTO_CAPTURE |
                  OHACP_FEAT_NOISE_CONTROL | OHACP_FEAT_ANC_DEBUG;
    hx_reset();
    hx_caps.has_noise = 1;
    hx_caps.noise.modes = OHACP_NOISECAP_ANC | OHACP_NOISECAP_TRANSPARENCY;
    hx_caps.noise.anc_levels = 2;
    hx_caps.ncodecs = 2;
    hx_caps.codecs[0] = (ohacp_codec_cap_t){OHACP_CODEC_IMA_ADPCM, 1u << OHACP_RATE_16000, 1u << OHACP_LAYOUT_MIX,
                                            1u << OHACP_DUR_20MS, 0, 0, 0};
    hx_caps.codecs[1] = (ohacp_codec_cap_t){OHACP_CODEC_PCM, 1u << OHACP_RATE_48000, 1u << OHACP_LAYOUT_ANC_MEASURE,
                                            1u << OHACP_DUR_10MS, 0, 0, 0};
    hx_reboot(); /* with these capabilities */
    D->bindings[0].used = D->bindings[1].used = 1;
    D->bindings[0].permissions = D->bindings[1].permissions = 15;
    hx_connect(247);
    s->active = 1;
    s->id = 1;
    s->slot = 1;
    s->permissions = 15;
    nsamples = 0;
}

static void collect(void)
{
    hx_msg_t m[HX_MSGS];
    size_t i, n = hx_recv(m, HX_MSGS);
    for (i = 0; i < n && nmsgs < HX_MSGS; i++) {
        msgs[nmsgs++] = m[i];
    }
}

/* ms of the low-latency path; the BLE task polls every poll_ms (0: never). */
static void run(uint32_t ms, uint32_t poll_ms)
{
    uint32_t i;
    while (ms-- > 0u) {
        for (i = 0; i < 48u; i++) {
            int16_t ref, err, out;
            noise = noise * 1664525u + 1013904223u;
            ref = (int16_t)((int32_t)(noise >> 20) - 2048);
            err = (int16_t)((int32_t)(noise >> 21) - 1024);
            out = ohacp_dev_anc_process(D, ref, err, 0);
            if (D->debug.started && nsamples < MAX_S) {
                in_ref[nsamples] = ref;
                in_err[nsamples] = err;
                played[nsamples++] = out;
            }
        }
        hx_now++;
        if (poll_ms > 0u && hx_now % poll_ms == 0u) {
            ohacp_dev_poll(D);
            collect();
        }
    }
}

static ohacp_req_t request(uint8_t op, const uint8_t *body, size_t len)
{
    ohacp_req_t q;
    memset(&q, 0, sizeof q);
    q.opcode = op;
    q.session = 1;
    q.seq = ++seq;
    q.body = body;
    q.body_len = len;
    return q;
}

/* Status of the response to the last request; *body: its body. */
static int status(uint8_t op, const uint8_t **body, size_t *len)
{
    size_t i;
    collect();
    for (i = nmsgs; i-- > 0u;) {
        if (msgs[i].data[0] == op && ohacp_get_u16(msgs[i].data + 2) == seq) {
            if (body != NULL) {
                *body = msgs[i].data + 5;
                *len = msgs[i].len - 5u;
            }
            return msgs[i].data[4];
        }
    }
    return -1;
}

static int measure(const ohacp_anc_measure_t *a, uint32_t *id)
{
    uint8_t b[OHACP_ANC_MEASURE_LEN];
    const uint8_t *body;
    size_t len;
    ohacp_wr_t w;
    ohacp_req_t q;
    int st;
    nmsgs = 0;
    nsamples = 0;
    ohacp_wr_init(&w, b, sizeof b);
    ohacp_anc_measure_write(&w, a);
    q = request(OHACP_OP_ANC_MEASURE, b, w.pos);
    ohacp_dev_anc_measure(D, &q, &D->sessions[0]);
    st = status(OHACP_OP_ANC_MEASURE, &body, &len);
    if (st == OHACP_ST_OK && id != NULL) {
        CHECK(len == 4u);
        *id = ohacp_get_u32(body);
    }
    return st;
}

static unsigned events(uint8_t code)
{
    unsigned n = 0;
    size_t i;
    collect();
    for (i = 0; i < nmsgs; i++) {
        n += msgs[i].data[0] == code;
    }
    return n;
}

static const ohacp_anc_measure_t SWEEP = {OHACP_STIMULUS_SWEEP, 0, 2, 100, 25, 100, 8000, 3801489},
                                 SILENT = {OHACP_STIMULUS_SILENT, 0, 1, 200, 0, 0, 0, 0};

/* The last RECORDING_STATE event of a recording: its state, *reason. */
static int rec_state(uint32_t id, uint8_t *reason)
{
    size_t i;
    collect();
    for (i = nmsgs; i-- > 0u;) {
        if (msgs[i].data[0] == OHACP_EV_RECORDING_STATE && ohacp_get_u32(msgs[i].data + 2) == id) {
            *reason = msgs[i].data[8];
            return msgs[i].data[6];
        }
    }
    return -1;
}

/* What is on flash of the newest recording: frames compared with what the path was given; returns the
 * frames per track, *gaps of them lost. */
static uint32_t stored(uint32_t *gaps)
{
    static uint8_t buf[960];
    ohacp_archive_cursor_t cur;
    ohacp_arec_t rec;
    uint32_t ids[8], next[2] = {0, 0}, lost[2] = {0, 0};
    uint16_t n = ohacp_archive_list(&D->rec.arc, ids, 8);
    int layout = -1;
    CHECK(n > 0u && ohacp_archive_seek(&D->rec.arc, ids[n - 1u], &cur) == 0);
    while (n > 0u && ohacp_archive_next(&D->rec.arc, &cur, &rec, buf, sizeof buf) > 0) {
        if (rec.type == OHACP_AREC_META) {
            layout = buf[8];
        } else if (rec.type == OHACP_AREC_FRAME) {
            const int16_t *want = rec.track == 0u ? in_ref : in_err;
            uint32_t i, bad = 0;
            CHECK(rec.seq == next[rec.track] && rec.len == 960u);
            for (i = 0; i < 480u; i++) {
                bad += (int16_t)ohacp_get_u16(buf + 2u * i) != want[rec.seq * 480u + i];
            }
            CHECK(bad == 0u);
            next[rec.track]++;
        } else if (rec.type == OHACP_AREC_GAP) {
            CHECK(rec.seq == next[rec.track] && rec.aux == OHACP_GAP_OVERFLOW);
            next[rec.track] += ohacp_get_u16(buf);
            lost[rec.track] += ohacp_get_u16(buf);
        }
    }
    CHECK(layout == OHACP_LAYOUT_ANC_MEASURE);
    CHECK(next[0] == next[1] && lost[0] == lost[1]);
    *gaps = lost[0];
    return next[0];
}

static void test_sweep(void)
{
    ohacp_sweep_params_t p = {100, 8000, 3801489, 100, 25};
    ohacp_sweep_t s;
    ohacp_noise_state_t on = {OHACP_LISTEN_ANC, 1, 0, 0};
    uint32_t id = 0, gaps, i, bad = 0, loud = 0;
    uint8_t reason = 0xFF;
    setup();
    D->noise.st = on;
    ohacp_dev_anc_apply(D);
    run(100, 10);
    CHECK(D->noise.anc.gain_q15 == 32767);
    CHECK(measure(&SWEEP, &id) == OHACP_ST_OK && id != 0u);
    CHECK(rec_state(id, &reason) == OHACP_RECSTATE_CAPTURING && reason == OHACP_RECREASON_CLIENT);
    CHECK(D->rec.srec[D->rec.rslot].access == 2u); /* only the binding of the session */
    run(10, 10);
    CHECK(nsamples == 0u && D->noise.anc.gain_q15 > 0); /* fading out first: 20 ms */
    run(265, 10);
    CHECK(rec_state(id, &reason) == OHACP_RECSTATE_CAPTURING);
    run(20, 10);
    CHECK(rec_state(id, &reason) == OHACP_RECSTATE_STOPPED && reason == OHACP_RECREASON_DEVICE_LOCAL);
    CHECK(!ohacp_dev_measuring(D));
    ohacp_sweep_init(&s, &p, 48000);
    for (i = 0; i < 12000u; i++) { /* sweep, pause, sweep, pause */
        bad += played[i] != ohacp_sweep_next(&s);
    }
    CHECK(bad == 0u);
    run(100, 10);
    CHECK(stored(&gaps) == 25u && gaps == 0u);
    CHECK(D->noise.anc.gain_q15 == 32767); /* ANC is back */
    nsamples = 0;
    run(10, 10);
    for (i = 0; i < nsamples; i++) {
        loud += played[i] != 0;
    }
    CHECK(loud > 100u);
}

/* 125 ms are 12.5 frames: the last one is completed with silence, not with another sweep. */
static void test_whole_frames(void)
{
    ohacp_anc_measure_t a = SWEEP;
    uint32_t id, gaps, i, bad = 0;
    setup();
    a.repeats = 1;
    CHECK(measure(&a, &id) == OHACP_ST_OK);
    run(200, 10);
    CHECK(stored(&gaps) == 13u && gaps == 0u);
    for (i = 6000; i < 6240u; i++) {
        bad += played[i] != 0;
    }
    CHECK(bad == 0u);
}

/* The BLE task is held up for longer than the queue covers. */
static void test_lost_frames(void)
{
    uint32_t id, gaps;
    setup();
    CHECK(measure(&SWEEP, &id) == OHACP_ST_OK);
    run(50, 10);
    run(80, 0);
    run(220, 10);
    CHECK(!ohacp_dev_measuring(D));
    /* 80 to 89 ms without a poll, 4 frames waiting, and the one that begins while there is no room */
    CHECK(stored(&gaps) == 25u && gaps >= 3u && gaps <= 6u);
    /* and until after the end: the last frames are missing, not silently left out */
    setup();
    CHECK(measure(&SWEEP, &id) == OHACP_ST_OK);
    run(200, 10);
    run(150, 0);
    run(100, 10);
    CHECK(stored(&gaps) == 25u && gaps >= 1u);
}

static void call(uint8_t state)
{
    ohacp_dev_set_call_state(D, state, state == OHACP_CALL_ACTIVE ? OHACP_ROUTE_DEVICE : OHACP_ROUTE_NONE,
                             OHACP_SCO_MSBC);
}

/* Calls come first: the sound stops at once, and the call is recorded as if nothing had been. */
static void test_call(uint8_t first)
{
    static const uint8_t policy[] = {1, OHACP_RETAIN_ARCHIVE, 0, 1, OHACP_LAYOUT_MIX, OHACP_CODEC_IMA_ADPCM,
                                     OHACP_RATE_16000, OHACP_DUR_20MS, 0, 0};
    ohacp_req_t q;
    uint32_t id, before, i, loud = 0;
    uint8_t reason = 0xFF;
    setup();
    q = request(OHACP_OP_SET_CAPTURE_POLICY, policy, sizeof policy);
    ohacp_dev_set_capture_policy(D, &q, &D->sessions[0]);
    CHECK(status(OHACP_OP_SET_CAPTURE_POLICY, NULL, NULL) == OHACP_ST_OK);
    CHECK(measure(&SWEEP, &id) == OHACP_ST_OK);
    run(105, 10);
    call(first);
    CHECK(!ohacp_dev_measuring(D));
    CHECK(rec_state(id, &reason) == OHACP_RECSTATE_STOPPED && reason == OHACP_RECREASON_CALL_START);
    before = nsamples;
    run(5, 10);
    for (i = before; i < nsamples; i++) {
        loud += played[i] != 0;
    }
    CHECK(loud == 0u);
    call(OHACP_CALL_ACTIVE);
    run(30, 10);
    CHECK(D->rec.id != id && D->rec.state == OHACP_RECSTATE_CAPTURING);
    CHECK(D->rec.cap.cfg.layout == OHACP_LAYOUT_MIX);
    CHECK(measure(&SWEEP, NULL) == OHACP_ST_BAD_STATE);
    call(OHACP_CALL_IDLE);
    run(300, 10);
    CHECK(measure(&SWEEP, &id) == OHACP_ST_OK); /* works again after the call */
}

static void test_refused(void)
{
    ohacp_anc_measure_t a = SWEEP;
    ohacp_req_t q = request(OHACP_OP_ACQUIRE_CONTROL, NULL, 0);
    uint8_t body[4], reason = 0xFF;
    uint32_t id;
    setup();
    a.amplitude = OHACP_CFG_ANC_MEASURE_PEAK_MAX;
    a.repeats = 1;
    CHECK(measure(&a, &id) == OHACP_ST_OK);
    /* no recording of its own, no control, no second one, no loading meanwhile */
    CHECK(measure(&a, NULL) == OHACP_ST_BAD_STATE);
    q.seq = ++seq;
    ohacp_dev_acquire_control(D, &q, &D->sessions[0]);
    CHECK(status(OHACP_OP_ACQUIRE_CONTROL, NULL, NULL) == OHACP_ST_CONTROLLED_BY_OTHER);
    ohacp_put_u32(body, id);
    q = request(OHACP_OP_STOP_RECORDING, body, 4);
    ohacp_dev_stop_recording(D, &q, &D->sessions[0]);
    CHECK(status(OHACP_OP_STOP_RECORDING, NULL, NULL) == OHACP_ST_OK);
    CHECK(rec_state(id, &reason) == OHACP_RECSTATE_STOPPED && reason == OHACP_RECREASON_CLIENT);
    CHECK(!ohacp_dev_measuring(D) && !D->debug.run);
    run(100, 10);
    a.amplitude++;
    CHECK(measure(&a, NULL) == OHACP_ST_INVALID_PARAM);
    a = SILENT;
    a.start_hz = 100;
    CHECK(measure(&a, NULL) == OHACP_ST_INVALID_PARAM);
    a = SILENT;
    a.duration_ms = 5000;
    CHECK(measure(&a, NULL) == OHACP_ST_STORAGE_FULL); /* 256 KiB hold 1.2 s */
    D->sessions[0].permissions = 15u & ~OHACP_PERM_STORAGE;
    CHECK(measure(&SWEEP, NULL) == OHACP_ST_NOT_PERMITTED);
    D->sessions[0].permissions = 15;
    D->rec.controller = 2;
    CHECK(measure(&SWEEP, NULL) == OHACP_ST_CONTROLLED_BY_OTHER);
    D->rec.controller = 0;
    call(OHACP_CALL_INCOMING); /* no recording yet, but a call */
    CHECK(measure(&SWEEP, NULL) == OHACP_ST_BAD_STATE);
    call(OHACP_CALL_IDLE);
    D->rec.controller = 1; /* its own: given up, and everybody is told */
    CHECK(measure(&SWEEP, NULL) == OHACP_ST_OK && D->rec.controller == 0u);
    CHECK(events(OHACP_EV_CONTROL_CHANGED) == 1u);
}

/* Events of the recording: number of them to a session; all of them must be for that one. */
static unsigned told(uint8_t session)
{
    unsigned n = 0;
    size_t i;
    collect();
    for (i = 0; i < nmsgs; i++) {
        if (msgs[i].data[0] == OHACP_EV_RECORDING_STATE) {
            CHECK(msgs[i].data[1] == session);
            n++;
        }
    }
    return n;
}

/* Only the binding that asked hears of a measurement, also with a new session; others would take it for
 * the recording of a call. */
static void test_audience(void)
{
    ohacp_anc_measure_t a = SILENT;
    ohacp_dev_session_t *other = &D->sessions[1];
    uint32_t id;
    setup();
    *other = D->sessions[0];
    other->id = 2;
    other->slot = 0;
    a.duration_ms = 1000;
    CHECK(measure(&a, &id) == OHACP_ST_OK && told(1) == 1u);
    CHECK(ohacp_dev_rec_audience(D) == 1);
    D->sessions[0].active = 0; /* its app is gone */
    CHECK(ohacp_dev_rec_audience(D) == -1);
    nmsgs = 0;
    ohacp_dev_rec_state_event(D, OHACP_RECREASON_CLIENT);
    CHECK(told(0) == 0u);
    D->sessions[0].active = 1;
    D->sessions[0].id = 7;
    run(1100, 10);
    CHECK(!ohacp_dev_measuring(D) && told(7) == 1u);
    CHECK(ohacp_dev_rec_audience(D) == 0); /* the next recording is everybody's again */
}

/* What it says does fit really fits. */
static void test_storage(void)
{
    ohacp_anc_measure_t a = SILENT;
    uint32_t id, gaps;
    setup();
    a.duration_ms = 1230;
    CHECK(measure(&a, NULL) == OHACP_ST_STORAGE_FULL);
    a.duration_ms = 1220;
    CHECK(measure(&a, &id) == OHACP_ST_OK);
    run(800, 10); /* only a second of the input is kept for the comparison */
    CHECK(ohacp_dev_measuring(D));
    run(700, 10);
    CHECK(!ohacp_dev_measuring(D) && !D->rec.arc_full);
    {
        ohacp_dev_srec_t *e = ohacp_dev_store_find(D, id, &D->sessions[0]);
        CHECK(e != NULL && e->end_seq[0] == 122u && (e->arc & OHACP_DEV_ARC_FULL) == 0u);
    }
    (void)gaps;
}

/* Deleted recordings are erased before or after a measurement, not during it (an erase holds up the BLE
 * task), and the flash filling up all the same does not cost a recording. */
static void test_flash_left_alone(int deleted)
{
    ohacp_anc_measure_t a = SILENT;
    uint32_t kept, gone, id, i;
    unsigned erases;
    setup();
    CHECK(measure(&a, &kept) == OHACP_ST_OK);
    run(300, 10);
    CHECK(measure(&a, &gone) == OHACP_ST_OK);
    run(300, 10);
    CHECK(measure(&a, &id) == OHACP_ST_OK);
    if (deleted) { /* otherwise the oldest recording is what could make room */
        ohacp_dev_srec_t *e = ohacp_dev_store_find(D, gone, &D->sessions[0]);
        CHECK(e != NULL);
        ohacp_dev_store_delete(D, (uint8_t)(e - D->rec.srec));
    }
    erases = hx_flash_erases;
    for (i = 2; i < HX_FLASH_SECTORS; i++) { /* nothing is free any more */
        if (D->rec.arc.sector_state[i] == OHACP_ARCH_FREE || D->rec.arc.sector_state[i] == OHACP_ARCH_BLANK) {
            D->rec.arc.sector_state[i] = OHACP_ARCH_BAD;
        }
    }
    run(150, 10);
    CHECK(ohacp_dev_measuring(D) && hx_flash_erases == erases);
    CHECK(ohacp_dev_store_find(D, kept, &D->sessions[0]) != NULL);
    run(200, 10);
    CHECK(!ohacp_dev_measuring(D) && (!deleted || hx_flash_erases > erases)); /* now */
    CHECK(ohacp_dev_store_find(D, kept, &D->sessions[0]) != NULL);
}

/* A path that does not run, or stops: ended with an error after a second. */
static void test_stall(void)
{
    uint32_t id, i;
    uint8_t reason = 0xFF;
    setup();
    CHECK(measure(&SWEEP, &id) == OHACP_ST_OK);
    for (i = 0; i < 99u; i++) {
        hx_now += 10;
        ohacp_dev_poll(D);
    }
    CHECK(ohacp_dev_measuring(D));
    hx_now += 10;
    ohacp_dev_poll(D);
    CHECK(!ohacp_dev_measuring(D));
    CHECK(rec_state(id, &reason) == OHACP_RECSTATE_STOPPED && reason == OHACP_RECREASON_ERROR);
}

/* The binding is removed, or this earbud becomes the secondary one. */
static void test_ended_elsewhere(void)
{
    uint32_t id;
    uint8_t reason = 0xFF;
    setup();
    CHECK(measure(&SWEEP, &id) == OHACP_ST_OK);
    run(50, 10);
    ohacp_dev_store_binding_removed(D, 1, OHACP_RECREASON_CLIENT);
    run(10, 10);
    CHECK(!ohacp_dev_measuring(D) && !D->debug.run && D->rec.state == OHACP_RECSTATE_STOPPED);
    setup();
    CHECK(measure(&SWEEP, &id) == OHACP_ST_OK);
    run(50, 10);
    ohacp_dev_tws_role(D, OHACP_TWS_SECONDARY);
    CHECK(!ohacp_dev_measuring(D) && !D->debug.run && D->rec.state == OHACP_RECSTATE_STOPPED);
    (void)reason;
}

/* The other earbud is not told of a measurement: it would wait for a call that never comes. */
static void test_not_handed_over(void)
{
    uint8_t m[96];
    uint32_t id;
    ohacp_wr_t w;
    setup();
    CHECK(measure(&SWEEP, &id) == OHACP_ST_OK);
    run(50, 10);
    ohacp_wr_init(&w, m, sizeof m);
    ohacp_dev_tws_rec_write(D, &w);
    CHECK(!w.err && (m[0] & 1u) == 0u);
}

static void test_keep_listening(void)
{
    ohacp_anc_measure_t a = SILENT;
    ohacp_noise_state_t on = {OHACP_LISTEN_ANC, 1, 0, 0};
    uint32_t id, gaps, i, bad = 0;
    int worst = 0;
    setup();
    D->noise.st = on;
    ohacp_dev_anc_apply(D);
    run(100, 10);
    CHECK(measure(&a, &id) == OHACP_ST_OK); /* silent: ANC goes off */
    run(300, 10);
    for (i = 0; i < 9600u; i++) {
        bad += played[i] != 0;
    }
    CHECK(bad == 0u);
    a.flags = OHACP_MEASUREFLAG_KEEP_LISTENING;
    CHECK(measure(&a, &id) == OHACP_ST_OK);
    run(300, 10);
    CHECK(stored(&gaps) == 20u && gaps == 0u);
    for (i = 0; i < 9600u; i++) { /* half of the outer microphone */
        int off = played[i] - in_ref[i] / 2;
        worst = off > worst ? off : -off > worst ? -off : worst;
    }
    CHECK(worst <= 5); /* the engine shapes its rounding error: 2 e1 - e2 - e0, each below 1, and the gain */
    CHECK(D->noise.anc.gain_q15 == 32767);
}

/* ANC that its protection had stopped does not come back because of a measurement. */
static void test_stopped_anc(void)
{
    uint32_t id;
    setup();
    D->noise.st.listen = OHACP_LISTEN_ANC;
    D->noise.st.level = 1;
    D->noise.st.flags = OHACP_NOISEFLAG_ANC_STOPPED;
    CHECK(measure(&SILENT, &id) == OHACP_ST_OK);
    run(400, 10);
    CHECK(!ohacp_dev_measuring(D) && D->noise.anc.gain_q15 == 0 && D->noise.anc.p == NULL);
}

/* ---- ANC_LOAD ---- */

static uint8_t block[OHACP_ANC_LOAD_MAX];

static size_t sign(const ohacp_anc_block_hdr_t *h, const ohacp_anc_params_t *p)
{
    ohacp_aes128_t aes;
    ohacp_cmac_t c;
    size_t n = ohacp_anc_block_write(h, p, block);
    ohacp_aes128_init(&aes, hx_design_key);
    ohacp_cmac_init(&c, &aes);
    ohacp_cmac_update(&c, block, n);
    ohacp_cmac_final(&c, block + n);
    return n + 16u;
}

static int piece(uint16_t off, uint16_t total, size_t len)
{
    uint8_t b[128];
    ohacp_anc_load_t a;
    ohacp_wr_t w;
    ohacp_req_t q;
    a.offset = off;
    a.total = total;
    a.data = block + off;
    a.len = len;
    nmsgs = 0;
    ohacp_wr_init(&w, b, sizeof b);
    ohacp_anc_load_write(&w, &a);
    q = request(OHACP_OP_ANC_LOAD, b, w.pos);
    ohacp_dev_anc_load(D, &q, &D->sessions[0]);
    return status(OHACP_OP_ANC_LOAD, NULL, NULL);
}

/* Sends the whole block; the status of the last piece. */
static int load(size_t total)
{
    size_t off = 0, n;
    int st = -1;
    for (; off < total; off += n) {
        n = total - off < 100u ? total - off : 100u;
        st = piece((uint16_t)off, (uint16_t)total, n);
        if (st != OHACP_ST_OK) {
            break;
        }
    }
    return st;
}

/* Gain of the whole path, in 1/1000. */
static int path_gain(void)
{
    int32_t out = 0;
    uint32_t i;
    for (i = 0; i < 4800u; i++) {
        out = ohacp_dev_anc_process(D, 10000, 0, 0);
    }
    return (int)(out / 10);
}

static int near(int v, int want)
{
    return v >= want - 2 && v <= want + 2;
}

static int select_level(uint8_t listen, uint8_t level)
{
    uint8_t b[3] = {listen, level, 0};
    ohacp_req_t q = request(OHACP_OP_SET_NOISE_CONTROL, b, 3);
    nmsgs = 0;
    ohacp_dev_set_noise(D, &q);
    return status(OHACP_OP_SET_NOISE_CONTROL, NULL, NULL);
}

static void test_load(void)
{
    ohacp_anc_block_hdr_t h = {12, OHACP_LISTEN_ANC, 2};
    ohacp_anc_params_t p = gain((1 << 28) + (1 << 27), OHACP_CFG_ANC_LOAD_LIMIT_MAX); /* three quarters */
    const uint8_t *body;
    size_t n, len, i;
    int events = 0;
    setup();
    CHECK(select_level(OHACP_LISTEN_ANC, 1) == OHACP_ST_OK);
    CHECK(near(path_gain(), 500));
    n = sign(&h, &p);
    CHECK(load(n) == OHACP_ST_OK);
    CHECK(status(OHACP_OP_ANC_LOAD, &body, &len) == OHACP_ST_OK && len == 4u && body[0] == OHACP_LISTEN_ANC && body[1] == 2u);
    run(10, 10);
    for (i = 0; i < nmsgs; i++) {
        events += msgs[i].data[0] == OHACP_EV_NOISE_STATE && msgs[i].data[2] == OHACP_LISTEN_ANC && msgs[i].data[3] == 2u;
    }
    CHECK(events == 1);
    CHECK(near(path_gain(), 750));
    CHECK(hx_noise_setting_len == 4 && hx_noise_setting[2] == 1u); /* the stored setting is still level 1 */
    CHECK(select_level(OHACP_LISTEN_ANC, 1) == OHACP_ST_OK && near(path_gain(), 500));
    CHECK(select_level(OHACP_LISTEN_ANC, 2) == OHACP_ST_OK && near(path_gain(), 750));
    p = gain(1 << 26, 16000); /* an eighth, again and again: the slot in use is never written */
    for (i = 0; i < 5u; i++) {
        const ohacp_anc_params_t *was = D->noise.anc.p;
        ohacp_anc_params_t copy = *was;
        p.ff[0].b1 = (int32_t)i;
        CHECK(load(sign(&h, &p)) == OHACP_ST_OK);
        CHECK(memcmp(was, &copy, sizeof copy) == 0);
        CHECK(near(path_gain(), 125));
    }
    h.level = 1; /* another level: 2 gets its built-in parameters back */
    CHECK(load(sign(&h, &p)) == OHACP_ST_OK && near(path_gain(), 125));
    CHECK(select_level(OHACP_LISTEN_ANC, 2) == OHACP_ST_OK && near(path_gain(), 250));
    CHECK(select_level(OHACP_LISTEN_ANC, 0) == OHACP_ST_OK && near(path_gain(), 125)); /* the default is level 1 */
    h.listen = OHACP_LISTEN_TRANSPARENCY; /* this build has no parameters for it */
    CHECK(select_level(OHACP_LISTEN_TRANSPARENCY, 0) == OHACP_ST_UNSUPPORTED);
    CHECK(load(sign(&h, &p)) == OHACP_ST_OK && near(path_gain(), 125));
    CHECK(select_level(OHACP_LISTEN_OFF, 0) == OHACP_ST_OK && path_gain() == 0);
    CHECK(select_level(OHACP_LISTEN_TRANSPARENCY, 1) == OHACP_ST_OK && near(path_gain(), 125));
    hx_reboot();
    CHECK(D->noise.st.listen == OHACP_LISTEN_OFF && path_gain() == 0); /* gone, and so is the mode */
}

static void test_load_refused(void)
{
    ohacp_anc_block_hdr_t h = {12, OHACP_LISTEN_ANC, 2};
    ohacp_anc_params_t good = gain((1 << 28) + (1 << 27), 16000), p;
    size_t n, i;
    setup();
    CHECK(select_level(OHACP_LISTEN_ANC, 1) == OHACP_ST_OK && near(path_gain(), 500));
    n = sign(&h, &good);
    for (i = 0; i < n; i += 3) { /* one bit anywhere */
        block[i] ^= 0x10u;
        CHECK(load(n) == OHACP_ST_NOT_PERMITTED);
        block[i] ^= 0x10u;
    }
    p = good;
    p.ff[0].a2 = 1 << 29; /* pole on the unit circle */
    CHECK(load(sign(&h, &p)) == OHACP_ST_INVALID_PARAM);
    p = good;
    p.ff_gain = -1;
    CHECK(load(sign(&h, &p)) == OHACP_ST_INVALID_PARAM);
    p = good;
    p.out_limit = OHACP_CFG_ANC_LOAD_LIMIT_MAX + 1;
    CHECK(load(sign(&h, &p)) == OHACP_ST_INVALID_PARAM);
    p.out_limit = 0;
    CHECK(load(sign(&h, &p)) == OHACP_ST_INVALID_PARAM);
    for (i = 0; i < 4u; i++) { /* listening mode and level that do not exist */
        static const uint8_t bad[4][2] = {{0, 1}, {3, 1}, {1, 0}, {1, 3}};
        ohacp_anc_block_hdr_t b = {12, 0, 0};
        b.listen = bad[i][0];
        b.level = bad[i][1];
        CHECK(load(sign(&b, &good)) == OHACP_ST_INVALID_PARAM);
    }
    n = sign(&h, &good);
    block[12] = 2; /* more sections than there are bytes, signed */
    {
        ohacp_aes128_t aes;
        ohacp_cmac_t c;
        ohacp_aes128_init(&aes, hx_design_key);
        ohacp_cmac_init(&c, &aes);
        ohacp_cmac_update(&c, block, n - 16u);
        ohacp_cmac_final(&c, block + n - 16u);
    }
    CHECK(load(n) == OHACP_ST_INVALID_PARAM);
    n = sign(&h, &good);
    CHECK(piece(20, (uint16_t)n, 10) == OHACP_ST_INVALID_PARAM); /* not the beginning */
    CHECK(piece(0, (uint16_t)n, 20) == OHACP_ST_OK);
    CHECK(piece(21, (uint16_t)n, 10) == OHACP_ST_INVALID_PARAM); /* a hole: start again */
    CHECK(piece(20, (uint16_t)n, 10) == OHACP_ST_INVALID_PARAM);
    CHECK(piece(0, (uint16_t)n, 20) == OHACP_ST_OK);
    CHECK(piece(20, (uint16_t)(n + 20u), 10) == OHACP_ST_INVALID_PARAM);
    CHECK(piece(0, 31, 20) == OHACP_ST_INVALID_PARAM);
    CHECK(piece(0, 393, 20) == OHACP_ST_INVALID_PARAM);
    D->sessions[0].permissions = 15u & ~OHACP_PERM_CONFIGURE;
    CHECK(load(n) == OHACP_ST_NOT_PERMITTED);
    D->sessions[0].permissions = 15;
    call(OHACP_CALL_INCOMING);
    CHECK(load(n) == OHACP_ST_BAD_STATE);
    call(OHACP_CALL_IDLE);
    CHECK(near(path_gain(), 500) && D->noise.st.level == 1u && D->debug.level == 0u); /* nothing changed by all this */
    {
        uint32_t id;
        CHECK(measure(&SILENT, &id) == OHACP_ST_OK);
        CHECK(load(n) == OHACP_ST_BAD_STATE);
        run(300, 10);
    }
    CHECK(load(n) == OHACP_ST_OK && near(path_gain(), 750));
}

/* The feature bit is announced only when everything it promises is there. */
static void test_available(void)
{
    setup();
    CHECK(ohacp_dev_debug_available(D));
    D->cfg.anc_design_key = NULL;
    CHECK(!ohacp_dev_debug_available(D));
    setup();
    hx_caps.codecs[1].rates = 1u << OHACP_RATE_16000; /* not the rate of the path */
    CHECK(!ohacp_dev_debug_available(D) && measure(&SWEEP, NULL) == OHACP_ST_UNSUPPORTED);
    setup();
    D->rec.arc_ready = 0; /* no flash: ANC_LOAD alone */
    CHECK(ohacp_dev_debug_available(D) && measure(&SWEEP, NULL) == OHACP_ST_UNSUPPORTED);
}

int main(void)
{
    hx_now = ohacp_test_clock(1000);
    test_sweep();
    test_whole_frames();
    test_lost_frames();
    test_call(OHACP_CALL_INCOMING);
    test_call(OHACP_CALL_ACTIVE);
    test_refused();
    test_audience();
    test_storage();
    test_flash_left_alone(1);
    test_flash_left_alone(0);
    test_stall();
    test_ended_elsewhere();
    test_not_handed_over();
    test_keep_listening();
    test_stopped_anc();
    test_load();
    test_load_refused();
    test_available();
    return ohacp_test_report("anc_debug_dev");
}
