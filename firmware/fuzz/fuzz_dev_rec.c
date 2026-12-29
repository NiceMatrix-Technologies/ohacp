/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Fuzz target for the recording pipeline. Each input first binds and authenticates a client
 * (so requests get past the authentication gate), then runs commands:
 *   0x00 op len body..   authenticated request (signed here) with fuzzer-chosen opcode / body
 *   0x01 st route sco    call state
 *   0x02 src n           capture n*16 PCM samples
 *   0x03 src len         capture one encoded frame of len bytes (len 0: lost frame)
 *   0x04 ms              advance time and poll
 *   0x05 k               move k link packets (0: all)
 *   0x06                 disconnect and reconnect (session lost)
 *   0x07 hi lo bit       damage one flash bit (worn cell); a second 0x07 cuts power in a write
 *   0x08                 reboot on the flash and settings left behind
 *   0x09 what which      a well-formed request (start, stop, policy, list, info, fetch, ...)
 *   0x0A len bytes..     a message of the other earbud (version byte added)
 *   0x0B which at xor    one of this earbud's own messages back to it, one byte changed
 *   0x0C what            role switch, link between the earbuds, ohacp_dev_tws_prepare
 *   0x0D len bytes..     number of the other party from the phone
 *   0x0E id l0 s0 l1 s1  a setting changed on the device, battery and state of the earbuds
 * The firmware is built with every optional feature: flash (ARCHIVE), automatic recording, noise
 * control, call recording notice, call number, device settings, two earbuds; a second time as development
 * firmware with ANC debugging, where 0x02 also runs the low-latency path. The port checks the platform
 * rules: no nested lock, no flash access under it, programming only inside a sector.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "ohacp/ohacp_auth.h"
#include "ohacp/ohacp_control.h"
#include "ohacp/ohacp_dev.h"
#include "ohacp/ohacp_registry.h"

#if OHACP_CFG_ANC_DEBUG
#include "ohacp/ohacp_anc_block.h"
#define REQUESTS 16u
#else
#define REQUESTS 14u
#endif

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static uint32_t now;
static uint32_t rng;
static uint8_t store[OHACP_CFG_BIND_SLOTS][OHACP_BINDING_REC_LEN];
static uint8_t used[OHACP_CFG_BIND_SLOTS];
static ohacp_dev_t dev;
static ohacp_caps_t caps;
static uint8_t rsp[1100];
static size_t rsp_len;

static uint32_t now_ms(void *u) { (void)u; return now; }
static void rnd(void *u, uint8_t *o, size_t n)
{
    (void)u;
    while (n-- > 0u) {
        rng = rng * 1664525u + 1013904223u;
        *o++ = (uint8_t)(rng >> 24);
    }
}
static int load(void *u, uint8_t s, uint8_t r[OHACP_BINDING_REC_LEN])
{
    (void)u;
    if (!used[s]) return -1;
    memcpy(r, store[s], OHACP_BINDING_REC_LEN);
    return 0;
}
static int save(void *u, uint8_t s, const uint8_t *r)
{
    (void)u;
    used[s] = r != NULL;
    if (r != NULL) memcpy(store[s], r, OHACP_BINDING_REC_LEN);
    return 0;
}
static void prompt(void *u, int a) { (void)u; (void)a; }

/* ---- platform with everything ---- */
#define SECTORS 10u
#define SECTOR  1024u
static uint8_t flash[SECTORS * SECTOR];
static uint8_t settings[6][64];
static int settings_len[6];
static uint8_t clip[4200];
static int locked;
static int power_cut; /* the next programming stops half-way and everything after it fails */

static void rule(int ok)
{
    if (!ok) {
        abort();
    }
}
static void lock(void *u) { (void)u; rule(locked == 0); locked = 1; }
static void unlock(void *u) { (void)u; rule(locked == 1); locked = 0; }
static int fl_read(void *u, uint32_t a, uint8_t *b, uint16_t n)
{
    (void)u;
    rule(!locked && a + n <= sizeof flash);
    memcpy(b, flash + a, n);
    return 0;
}
static int fl_prog(void *u, uint32_t a, const uint8_t *b, uint16_t n)
{
    uint16_t i, end = power_cut ? (uint16_t)(n / 2u) : n;
    (void)u;
    rule(!locked && a % 4u == 0u && n % 4u == 0u && a + n <= sizeof flash);
    rule(a / SECTOR == (a + n - 1u) / SECTOR);
    if (power_cut == 2) {
        return -1;
    }
    for (i = 0; i < end; i++) {
        flash[a + i] &= b[i];
    }
    power_cut = power_cut ? 2 : 0;
    return power_cut ? -1 : 0;
}
static int fl_erase(void *u, uint16_t s)
{
    (void)u;
    rule(!locked && s < SECTORS);
    if (power_cut == 2) {
        return -1;
    }
    memset(flash + s * SECTOR, 0xFF, SECTOR);
    return 0;
}
static int set_load(void *u, uint8_t k, uint8_t *b, uint16_t cap)
{
    (void)u;
    rule(k < 6u);
    if (settings_len[k] < 0 || settings_len[k] > (int)cap) return -1;
    memcpy(b, settings[k], (size_t)settings_len[k]);
    return settings_len[k];
}
static int set_store(void *u, uint8_t k, const uint8_t *b, uint16_t n)
{
    (void)u;
    rule(k < 6u && n <= sizeof settings[0]);
    memcpy(settings[k], b, n);
    settings_len[k] = n;
    return 0;
}
static int noise_apply(void *u, uint8_t listen, uint8_t level) { (void)u; (void)level; return listen > 2u; }
/* The last messages to the other earbud. */
static uint8_t tws_msg[8][OHACP_DEV_TWS_MSG_MAX];
static uint16_t tws_len[8];
static unsigned tws_n;
static int tws_send(void *u, const uint8_t *m, uint16_t n)
{
    (void)u;
    rule(!locked && n > 2u && n <= OHACP_DEV_TWS_MSG_MAX);
    if ((now & 7u) == 3u) {
        return -1; /* busy */
    }
    memcpy(tws_msg[tws_n % 8u], m, n);
    tws_len[tws_n++ % 8u] = n;
    return 0;
}
static int notice_read(void *u, uint32_t off, uint8_t *b, uint16_t n)
{
    (void)u;
    if (off + n > sizeof clip) return -1;
    memcpy(b, clip + off, n);
    return 0;
}
static int notice_write(void *u, uint32_t off, const uint8_t *b, uint16_t n)
{
    (void)u;
    if (off + n > sizeof clip) return -1;
    memcpy(clip + off, b, n);
    return 0;
}

/* The device's own settings: only values it offers may arrive. */
static const uint8_t offers[] = {
    OHACP_SET_EQ_PRESET, 3, 0, 1, 255, OHACP_SET_EQ_CUSTOM, 5, 12, 62, 0, 250, 0, OHACP_SET_KEYS, 5, 3, 7, 0, 0, 0,
    OHACP_SET_MULTIPOINT, 0, OHACP_SET_AUTO_OFF, 2, 0, 30, OHACP_SET_PROMPT_LANGUAGE, 5, 'e', 'n', ',', 'z', 'h',
    OHACP_SET_NAME, 1, 32};
static uint8_t own[11][OHACP_SETTING_VALUE_MAX], own_len[11];
static int own_get(void *u, uint8_t id, uint8_t *b, uint8_t cap)
{
    (void)u;
    rule(id < 11u && own_len[id] <= cap);
    memcpy(b, own[id], own_len[id]);
    return own_len[id];
}
static int own_set(void *u, uint8_t id, const uint8_t *v, uint8_t n)
{
    ohacp_setting_t c, s;
    (void)u;
    s.id = id;
    s.len = n;
    s.val = v;
    rule(ohacp_setting_find(offers, sizeof offers, id, &c) && ohacp_setting_valid(&c, &s));
    memcpy(own[id], v, n);
    own_len[id] = n;
    return 0;
}
static int act(void *u, uint8_t action, uint8_t arg)
{
    (void)u;
    rule(action == OHACP_ACTION_FACTORY_RESET || (arg & ~(OHACP_PART_LEFT | OHACP_PART_RIGHT)) == 0u);
    return 0;
}

#if OHACP_CFG_ANC_DEBUG
static const uint8_t design_key[16] = {7};
static uint16_t load_pos; /* pieces of ANC_LOAD follow each other, mostly */

/* A piece of a signed parameter block; which chooses its values and whether they are good. */
static void load_piece(uint8_t which, ohacp_wr_t *w)
{
    static uint8_t block[OHACP_ANC_LOAD_MAX];
    ohacp_anc_block_hdr_t h = {which, 1, 1};
    ohacp_anc_params_t p;
    ohacp_anc_load_t a;
    ohacp_aes128_t aes;
    ohacp_cmac_t c;
    size_t n;
    memset(&p, 0, sizeof p);
    p.nff = (uint8_t)(which % 7u);
    p.nfb = (uint8_t)(which >> 4 & 3u);
    p.ff_gain = p.fb_gain = 32767;
    p.out_limit = (which & 0x40u) != 0u ? 16000 : 32767;
    p.ff[0].b0 = p.fb[0].b0 = 1 << 28;
    p.ff[0].a2 = (which & 0x80u) != 0u ? 1 << 29 : 0;
    n = ohacp_anc_block_write(&h, &p, block);
    ohacp_aes128_init(&aes, design_key);
    ohacp_cmac_init(&c, &aes);
    ohacp_cmac_update(&c, block, n);
    ohacp_cmac_final(&c, block + n);
    a.total = (uint16_t)(n + 16u);
    load_pos = load_pos < a.total ? load_pos : 0u;
    a.offset = load_pos;
    a.data = block + load_pos;
    a.len = a.total - load_pos < 100 ? (size_t)(a.total - load_pos) : 100u;
    load_pos = (uint16_t)(load_pos + a.len);
    ohacp_anc_load_write(w, &a);
}
#endif

static void boot(void)
{
    static const ohacp_dev_port_t port = {now_ms, rnd, load, save, prompt, NULL, NULL, NULL,
                                          lock, unlock, NULL, fl_read, fl_prog, fl_erase,
                                          set_load, set_store, noise_apply, notice_read,
                                          notice_write, tws_send, own_get, own_set, act};
    ohacp_dev_cfg_t cfg;
    memset(&cfg, 0, sizeof cfg);
    cfg.caps = &caps;
    cfg.features = OHACP_FEAT_CALL_DUAL | OHACP_FEAT_CALL_MIX | OHACP_FEAT_CALL_UPLINK |
                   OHACP_FEAT_CALL_DOWNLINK | OHACP_FEAT_SPOOL | OHACP_FEAT_SPOOL_VOLATILE |
                   OHACP_FEAT_TIME_ANCHOR | OHACP_FEAT_OFFLINE | OHACP_FEAT_AUTO_CAPTURE |
                   OHACP_FEAT_NOISE_CONTROL | OHACP_FEAT_RECORDING_NOTICE | OHACP_FEAT_CALL_NUMBER |
                   OHACP_FEAT_SETTINGS | OHACP_FEAT_DEVICE_STATE;
    cfg.flash_sectors = SECTORS;
    cfg.flash_sector_size = SECTOR;
    cfg.flash_prog_unit = 4;
    power_cut = 0;
#if OHACP_CFG_ANC_DEBUG
    {
        ohacp_dev_port_t p = port;
        p.noise_apply = NULL; /* the OpenANC engine */
        cfg.features |= OHACP_FEAT_ANC_DEBUG;
        cfg.anc_rate_hz = 8000;
        cfg.anc_design_key = design_key;
        ohacp_dev_init(&dev, &cfg, &p);
    }
#else
    ohacp_dev_init(&dev, &cfg, &port);
#endif
    ohacp_dev_connected(&dev, 247);
}

/* Drains the device; keeps the last single-packet control response. */
static void drain(void)
{
    uint8_t pkt[600];
    size_t n;
    rsp_len = 0;
    while ((n = ohacp_dev_tx_next(&dev, pkt, sizeof pkt)) > 0u) {
        if ((pkt[0] & 0x30u) == 0u && (pkt[0] & 0xC0u) == 0xC0u && n - 1u <= sizeof rsp &&
            pkt[1] < 0x80u) {
            memcpy(rsp, pkt + 1, n - 1u); /* single-packet control response */
            rsp_len = n - 1u;
        }
    }
}

/* Writes a message as link packets (MTU 247), then drains. */
static void xfer(const uint8_t *msg, size_t len)
{
    ohacp_frag_t f;
    uint8_t pkt[600];
    size_t n;
    ohacp_frag_init(&f, OHACP_CH_CONTROL, msg, len);
    while ((n = ohacp_frag_next(&f, 2, pkt, 244)) > 0u) {
        ohacp_dev_on_rx(&dev, pkt, n);
    }
    drain();
}

static void unauth(uint8_t op, const uint8_t *body, size_t len)
{
    uint8_t m[64];
    ohacp_wr_t w;
    ohacp_wr_init(&w, m, sizeof m);
    ohacp_req_write_hdr(&w, op, 0, (uint16_t)rng);
    ohacp_wr_bytes(&w, body, len);
    xfer(m, w.pos);
}

/* Binds key 0x42.. and authenticates; returns the session number (0 on failure). */
static uint8_t login(ohacp_aes128_t *sk)
{
    uint8_t key[16], body[17], ctx[OHACP_AUTH_CTX_LEN], skb[16], mac_d[8];
    ohacp_rsp_t r;
    memset(key, 0x42, sizeof key);
    if (!used[0]) {
        memcpy(body, key, 16);
        body[16] = 0x0F;
        unauth(OHACP_OP_BIND_REQUEST, body, 17);
        ohacp_dev_bind_confirm(&dev, 1);
        drain();
    }
    body[0] = 1;
    memset(body + 1, 0xC1, 8);
    unauth(OHACP_OP_AUTH_CHALLENGE, body, 9);
    if (ohacp_rsp_parse(rsp, rsp_len, &r) != 0 || r.body_len < 16u) {
        return 0;
    }
    ohacp_auth_ctx(ctx, 1, body + 1, r.body, dev.cfg.device_id);
    ohacp_auth_derive(key, ctx, mac_d, body + 1, skb);
    unauth(OHACP_OP_AUTH_PROVE, body, 9);
    if (ohacp_rsp_parse(rsp, rsp_len, &r) != 0 || r.status != 0u || r.body_len < 2u) {
        return 0;
    }
    ohacp_aes128_init(sk, skb);
    return r.body[0];
}

/* An existing recording id: the current one, one of the table or of the flash index. */
static uint32_t some_id(uint8_t which)
{
    if (which % 3u == 1u) {
        return dev.rec.srec[which / 3u % OHACP_DEV_SREC_N].id;
    }
    return which % 3u == 2u ? dev.rec.aidx[which / 3u % OHACP_CFG_ARCHIVE_RECORDINGS].id : dev.rec.id;
}

/* Body of a well-formed request; returns its opcode. */
static uint8_t request(uint8_t what, uint8_t which, ohacp_wr_t *w)
{
    static const uint8_t prefs[] = {2, OHACP_LAYOUT_DUAL, OHACP_CODEC_IMA_ADPCM, OHACP_RATE_8000,
                                    OHACP_DUR_20MS, 0, 0, OHACP_LAYOUT_UPLINK, OHACP_CODEC_MSBC,
                                    OHACP_RATE_16000, OHACP_DUR_7_5MS, 0, 0};
    static const uint8_t audio[84] = {0};
    ohacp_notice_write_t nw;
    ohacp_noise_state_t ns;
    switch (what % REQUESTS) {
    case 0:
    case 1:
        ohacp_wr_u8(w, what % REQUESTS == 0u ? OHACP_RETAIN_ARCHIVE : (uint8_t)(which % 3u));
        ohacp_wr_u8(w, which >> 7);
        ohacp_wr_bytes(w, prefs, sizeof prefs);
        return OHACP_OP_START_RECORDING;
    case 2:
        ohacp_wr_u32(w, dev.rec.id);
        return OHACP_OP_STOP_RECORDING;
    case 3:
        ohacp_wr_u8(w, 1);
        ohacp_wr_u8(w, OHACP_RETAIN_ARCHIVE);
        ohacp_wr_u8(w, 1);
        ohacp_wr_bytes(w, prefs, sizeof prefs);
        return OHACP_OP_SET_CAPTURE_POLICY;
    case 4:
        ohacp_wr_u16(w, which & 3u);
        ohacp_wr_u8(w, 8);
        return OHACP_OP_LIST_RECORDINGS;
    case 5:
        ohacp_wr_u32(w, some_id(which));
        ohacp_wr_u16(w, which >> 5);
        return OHACP_OP_GET_RECORDING_INFO;
    case 6:
    case 7:
        ohacp_wr_u32(w, some_id(which));
        ohacp_wr_u8(w, 3);
        ohacp_wr_u32(w, which >> 4);
        ohacp_wr_u32(w, 0xFFFFFFFFu);
        return OHACP_OP_FETCH;
    case 8:
        ohacp_wr_u32(w, some_id(which));
        return OHACP_OP_DELETE_RECORDING;
    case 9:
        return OHACP_OP_ACQUIRE_CONTROL;
    case 10:
        ohacp_wr_u32(w, some_id(which));
        ohacp_wr_u8(w, 1);
        ohacp_wr_u8(w, 0);
        ohacp_wr_u32(w, which);
        return OHACP_OP_ACK_COMMIT;
    case 11: /* the only frame of a clip, or one of many: the checksum then never fits */
        memset(&nw, 0, sizeof nw);
        nw.total = (which & 1u) != 0u ? sizeof audio : 840u;
        nw.offset = (which & 1u) != 0u ? 0u : (uint32_t)(which >> 1) % 10u * 84u;
        nw.crc = ohacp_crc32(0, audio, sizeof audio);
        nw.data = audio;
        nw.data_len = sizeof audio;
        ohacp_notice_write_write(w, &nw);
        return OHACP_OP_WRITE_NOTICE_AUDIO;
    case 12:
        memset(&ns, 0, sizeof ns);
        ns.listen = which & 3u;
        ns.level = (uint8_t)(which >> 2 & 3u);
        ns.uplink_nr = (uint8_t)(which >> 4 & 1u);
        ohacp_noise_set_write(w, &ns);
        return OHACP_OP_SET_NOISE_CONTROL;
#if OHACP_CFG_ANC_DEBUG
    case 14: {
        ohacp_anc_measure_t am = {(uint8_t)(which & 1u), 0, 1, 100, 0, 0, 0, 0};
        if (am.stimulus == OHACP_STIMULUS_SWEEP) {
            am.start_hz = 100;
            am.amplitude = 8000;
            am.growth = 11404468;
            am.repeats = (uint8_t)(1u + (which >> 6));
        } else {
            am.flags = (uint8_t)(which >> 1 & 1u);
        }
        ohacp_anc_measure_write(w, &am);
        return OHACP_OP_ANC_MEASURE;
    }
    case 15:
        load_piece(which, w);
        return OHACP_OP_ANC_LOAD;
#endif
    default:
        ohacp_wr_u8(w, 1);
        return (which & 1u) != 0u ? OHACP_OP_SET_RECORDING_NOTICE : OHACP_OP_GRANT_ACCESS;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    ohacp_aes128_t sk;
    uint8_t session, m[300], frame[400];
    int16_t pcm[16 * 255];
    uint32_t counter = 0;
    size_t pos = 0, i;
    ohacp_wr_t w;

    now = 1000;
    rng = 7;
    memset(used, 0, sizeof used);
    ohacp_caps_init(&caps);
    caps.ncodecs = 2;
#if OHACP_CFG_ANC_DEBUG
    caps.ncodecs = 3;
    caps.codecs[2] = (ohacp_codec_cap_t){OHACP_CODEC_PCM, 1u << OHACP_RATE_8000, 1u << OHACP_LAYOUT_ANC_MEASURE,
                                         1u << OHACP_DUR_10MS, 0, 0, 0};
    load_pos = 0;
#endif
    caps.codecs[0] = (ohacp_codec_cap_t){OHACP_CODEC_IMA_ADPCM, 0x05, 0x0F, 0x1E, 0, 0, 0};
    caps.codecs[1] = (ohacp_codec_cap_t){OHACP_CODEC_MSBC, 0x04, 0x0F, 0x01, 0, 0, 1};
    caps.has_noise = 1;
    caps.noise = (ohacp_noise_cap_t){0x07, 2, 2};
    caps.has_notice = 1;
    caps.notice = (ohacp_notice_cap_t){0x07, 1000};
    caps.settings = offers;
    caps.settings_len = sizeof offers;
    caps.actions = 3;
    caps.find_parts = OHACP_PART_LEFT | OHACP_PART_RIGHT;
    memset(own_len, 0, sizeof own_len);
    memset(flash, 0xFF, sizeof flash);
    memset(settings_len, 0xFF, sizeof settings_len); /* -1: nothing stored */
    memset(clip, 0, sizeof clip);
    locked = 0;
    memset(tws_len, 0, sizeof tws_len);
    tws_n = 0;
    boot();
    session = login(&sk);

    while (pos < size) {
        uint8_t cmd = data[pos++];
        uint8_t a = pos < size ? data[pos] : 0, b = pos + 1 < size ? data[pos + 1] : 0;
        switch (cmd % 15u) {
        case 0: { /* authenticated request */
            size_t len = b, avail;
            pos += 2;
            avail = size - (pos < size ? pos : size);
            len = len < avail ? len : avail;
            len = len < 200u ? len : 200u;
            ohacp_wr_init(&w, m, sizeof m);
            ohacp_req_write_hdr(&w, a, session, (uint16_t)++counter);
            ohacp_wr_bytes(&w, data + pos, len);
            ohacp_req_tag(&sk, counter, m, w.pos, m + w.pos);
            xfer(m, w.pos + 4u);
            pos += len;
            break;
        }
        case 1:
            ohacp_dev_set_call_state(&dev, (uint8_t)(a % 5u), (uint8_t)(b % 3u),
                                     (uint8_t)(pos + 2 < size ? data[pos + 2] % 5u : 2u));
            pos += 3;
            break;
        case 2:
            for (i = 0; i < 16u * b && i < sizeof pcm / sizeof pcm[0]; i++) {
                pcm[i] = (int16_t)(uint16_t)(i * 977u + a);
            }
            ohacp_dev_uplink_process(&dev, pcm, i, (a & 4u) != 0u ? 16000u : 8000u);
            ohacp_dev_downlink_process(&dev, pcm, i, 16000u);
            ohacp_dev_capture_pcm(&dev, (uint8_t)(1u + a % 3u), pcm, i, (uint64_t)now * 1000u);
#if OHACP_CFG_ANC_DEBUG
            for (i = 0; i < 16u * b && i < sizeof pcm / sizeof pcm[0]; i++) {
                (void)ohacp_dev_anc_process(&dev, pcm[i], (int16_t)a, 0);
            }
#endif
            pos += 2;
            break;
        case 3:
            memset(frame, a, sizeof frame);
            ohacp_dev_capture_frame(&dev, (uint8_t)(1u + a % 3u), b ? frame : NULL, b,
                                    OHACP_TIME_UNKNOWN);
            pos += 2;
            break;
        case 4:
            now += (uint32_t)a * 20u;
            ohacp_dev_poll(&dev);
            pos += 1;
            break;
        case 5: {
            uint8_t pkt[600];
            unsigned k = 0;
            while ((a == 0u || k < a) && ohacp_dev_tx_next(&dev, pkt, sizeof pkt) > 0u) {
                k++;
            }
            pos += 1;
            break;
        }
        case 7:
            if (power_cut == 0 && pos + 2 < size && (data[pos + 2] & 0x80u) != 0u) {
                power_cut = 1;
            } else {
                flash[((uint32_t)a << 8 | b) % sizeof flash] ^=
                    (uint8_t)(1u << (pos + 2 < size ? data[pos + 2] & 7u : 0u));
            }
            pos += 3;
            break;
        case 9: {
            uint8_t body[128], op;
            ohacp_wr_t bw;
            ohacp_wr_init(&bw, body, sizeof body);
            op = request(a, b, &bw);
            ohacp_wr_init(&w, m, sizeof m);
            ohacp_req_write_hdr(&w, op, session, (uint16_t)++counter);
            ohacp_wr_bytes(&w, body, bw.pos);
            ohacp_req_tag(&sk, counter, m, w.pos, m + w.pos);
            xfer(m, w.pos + 4u);
            pos += 2;
            break;
        }
        case 10: { /* the other earbud says something */
            size_t len = a, avail;
            pos += 1;
            avail = size - (pos < size ? pos : size);
            len = len < avail ? len : avail;
            len = len < 250u ? len : 250u;
            m[0] = 1;
            memcpy(m + 1, data + pos, len);
            ohacp_dev_tws_receive(&dev, m, len + 1u);
            pos += len;
            break;
        }
        case 11: {
            uint16_t n = tws_len[a % 8u];
            if (n > 0u) {
                memcpy(m, tws_msg[a % 8u], n);
                m[b % n] ^= pos + 2 < size ? data[pos + 2] : 0u;
                ohacp_dev_tws_receive(&dev, m, n);
            }
            pos += 3;
            break;
        }
        case 12:
            if (a % 8u < 2u) {
                ohacp_dev_tws_role(&dev, a & 1u);
            } else if (a % 8u < 4u) {
                ohacp_dev_tws_link(&dev, a & 1u);
            } else {
                (void)ohacp_dev_tws_prepare(&dev);
            }
            pos += 1;
            break;
        case 13: { /* number of the other party */
            size_t len = a, avail;
            pos += 1;
            avail = size - (pos < size ? pos : size);
            len = len < avail ? len : avail;
            ohacp_dev_set_call_number(&dev, b, (const char *)data + pos, len);
            pos += len;
            break;
        }
        case 14: { /* a button changed a setting; battery and state */
            ohacp_device_state_t s;
            for (i = 0; i < 6u; i++) {
                uint8_t v = pos + i < size ? data[pos + i] : 0u;
                if ((i & 1u) == 0u) {
                    s.part[i / 2u].level = v;
                } else {
                    s.part[i / 2u].state = v;
                }
            }
            ohacp_dev_setting_changed(&dev, b);
            ohacp_dev_set_state(&dev, &s);
            pos += 6;
            break;
        }
        case 8:
            boot();
            session = login(&sk);
            counter = 0;
            break;
        default:
            ohacp_dev_disconnected(&dev);
            ohacp_dev_connected(&dev, 247);
            session = login(&sk);
            counter = 0;
            break;
        }
    }
    ohacp_dev_disconnected(&dev);
    return 0;
}
