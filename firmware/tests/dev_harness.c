/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "dev_harness.h"

#include <string.h>

#include "ohacp/ohacp_link.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp_test.h"

ohacp_dev_t hx_dev;
ohacp_caps_t hx_caps;
uint32_t hx_now;
int hx_prompt;
int hx_store_fail;
unsigned hx_store_writes;
int hx_lock_depth;

static uint8_t store[OHACP_CFG_BIND_SLOTS][OHACP_BINDING_REC_LEN];
static uint8_t store_used[OHACP_CFG_BIND_SLOTS];
static uint32_t rng = 0x12345678u;
static uint16_t mtu = 23;

static uint32_t now_ms(void *user)
{
    (void)user;
    return hx_now;
}

static void random_bytes(void *user, uint8_t *out, size_t n)
{
    (void)user;
    while (n-- > 0u) {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        *out++ = (uint8_t)rng;
    }
}

static int load(void *user, uint8_t slot, uint8_t rec[OHACP_BINDING_REC_LEN])
{
    (void)user;
    if (!store_used[slot]) {
        return -1;
    }
    memcpy(rec, store[slot], OHACP_BINDING_REC_LEN);
    return 0;
}

static int save(void *user, uint8_t slot, const uint8_t *rec)
{
    (void)user;
    if (hx_store_fail == 1 || (hx_store_fail == 2 && rec == NULL)) {
        return -1;
    }
    hx_store_writes++;
    store_used[slot] = rec != NULL;
    if (rec != NULL) {
        memcpy(store[slot], rec, OHACP_BINDING_REC_LEN);
    }
    return 0;
}

static void prompt(void *user, int active)
{
    (void)user;
    hx_prompt = active;
}

static uint8_t battery(void *user)
{
    (void)user;
    return 87;
}

static uint64_t now_us(void *user)
{
    (void)user;
    return (uint64_t)hx_now * 1000u + 5u;
}

/* Non-reentrant lock: a nested call would deadlock on a real RTOS mutex. */
static void lock(void *user)
{
    (void)user;
    CHECK(hx_lock_depth == 0);
    hx_lock_depth++;
}

static void unlock(void *user)
{
    (void)user;
    CHECK(hx_lock_depth == 1);
    hx_lock_depth--;
}

/* NOR flash for ARCHIVE: programs only 1 -> 0, erases sectors to 0xFF. */
uint8_t hx_flash[HX_FLASH_SECTORS * HX_FLASH_SECTOR];
uint16_t hx_flash_sectors;
unsigned hx_flash_erases, hx_flash_progs;
int hx_flash_fail;

static int fl_read(void *user, uint32_t addr, uint8_t *buf, uint16_t n)
{
    (void)user;
    CHECK(hx_lock_depth == 0); /* nor read there: flash may be slow, capture would wait */
    CHECK(addr + n <= sizeof hx_flash);
    memcpy(buf, hx_flash + addr, n);
    return 0;
}

static int fl_prog(void *user, uint32_t addr, const uint8_t *data, uint16_t n)
{
    uint16_t i;
    (void)user;
    CHECK(addr % HX_FLASH_UNIT == 0u && n % HX_FLASH_UNIT == 0u && n <= OHACP_CFG_ARCHIVE_PROG_MAX);
    CHECK(addr / HX_FLASH_SECTOR == (addr + n - 1u) / HX_FLASH_SECTOR);
    CHECK(hx_lock_depth == 0); /* flash is never written inside the capture critical section */
    if (hx_flash_fail) {
        return -1;
    }
    for (i = 0; i < n; i++) {
        CHECK((hx_flash[addr + i] & data[i]) == data[i]);
        hx_flash[addr + i] &= data[i];
    }
    hx_flash_progs++;
    return 0;
}

static int fl_erase(void *user, uint16_t sector)
{
    (void)user;
    CHECK(sector < HX_FLASH_SECTORS);
    CHECK(hx_lock_depth == 0);
    memset(hx_flash + (uint32_t)sector * HX_FLASH_SECTOR, 0xFF, HX_FLASH_SECTOR);
    hx_flash_erases++;
    return 0;
}

/* Settings store: capture policy (hx_setting) and noise control (hx_noise_setting). */
uint8_t hx_setting[64];
int hx_setting_len = -1;
unsigned hx_setting_writes;
uint8_t hx_noise_setting[8];
int hx_noise_setting_len = -1;
uint8_t hx_notice_setting[64];
int hx_notice_setting_len = -1;
uint8_t hx_id_setting[8];
int hx_id_setting_len = -1;
unsigned hx_id_writes;

static int set_load(void *user, uint8_t key, uint8_t *buf, uint16_t cap)
{
    uint8_t *v = key == OHACP_SETTING_NOISE    ? hx_noise_setting
                 : key == OHACP_SETTING_NOTICE ? hx_notice_setting
                                               : hx_setting;
    int len = key == OHACP_SETTING_NOISE    ? hx_noise_setting_len
              : key == OHACP_SETTING_NOTICE ? hx_notice_setting_len
                                            : hx_setting_len;
    (void)user;
    if (key == OHACP_SETTING_RECORDING_ID && hx_id_setting_len >= 0 && hx_id_setting_len <= cap) {
        memcpy(buf, hx_id_setting, (size_t)hx_id_setting_len);
        return hx_id_setting_len;
    }
    if ((key != OHACP_SETTING_CAPTURE_POLICY && key != OHACP_SETTING_NOISE && key != OHACP_SETTING_NOTICE) ||
        len < 0 || len > cap) {
        return -1;
    }
    memcpy(buf, v, (size_t)len);
    return len;
}

static int set_store(void *user, uint8_t key, const uint8_t *data, uint16_t len)
{
    (void)user;
    if (key == OHACP_SETTING_RECORDING_ID) {
        CHECK(len <= sizeof hx_id_setting);
        hx_id_writes++;
        if (hx_store_fail) {
            return -1;
        }
        memcpy(hx_id_setting, data, len);
        hx_id_setting_len = len;
        return 0;
    }
    if (key == OHACP_SETTING_TWS) {
        return 0; /* change counts of a pair: not kept here */
    }
    CHECK((key == OHACP_SETTING_CAPTURE_POLICY && len <= sizeof hx_setting) ||
          (key == OHACP_SETTING_NOISE && len <= sizeof hx_noise_setting) ||
          (key == OHACP_SETTING_NOTICE && len <= sizeof hx_notice_setting));
    if (hx_store_fail) {
        return -1;
    }
    if (key == OHACP_SETTING_NOTICE) {
        memcpy(hx_notice_setting, data, len);
        hx_notice_setting_len = len;
    } else if (key == OHACP_SETTING_NOISE) {
        memcpy(hx_noise_setting, data, len);
        hx_noise_setting_len = len;
    } else {
        memcpy(hx_setting, data, len);
        hx_setting_len = len;
    }
    hx_setting_writes++;
    return 0;
}

/* The chip's listening mode (noise control). */
unsigned hx_noise_applies;
uint8_t hx_noise_listen, hx_noise_level;
int hx_noise_fail;

static int noise_apply(void *user, uint8_t listen, uint8_t level)
{
    (void)user;
    hx_noise_applies++;
    hx_noise_listen = listen;
    hx_noise_level = level;
    return hx_noise_fail ? -1 : 0;
}

/* Notice audio storage (call recording notice). */
uint8_t hx_notice_flash[HX_NOTICE_FLASH];
int hx_notice_port;
int hx_notice_read_fail;
unsigned hx_notice_writes, hx_notice_reads;
const uint8_t *hx_notice_builtin;
uint32_t hx_notice_builtin_len;

static int notice_read(void *user, uint32_t off, uint8_t *buf, uint16_t n)
{
    (void)user;
    hx_notice_reads++;
    if (hx_notice_read_fail || off + n > sizeof hx_notice_flash) {
        return -1;
    }
    memcpy(buf, hx_notice_flash + off, n);
    return 0;
}

static int notice_write(void *user, uint32_t off, const uint8_t *data, uint16_t n)
{
    (void)user;
    CHECK(hx_dev.call.state == OHACP_CALL_IDLE); /* never during a call */
    if (hx_flash_fail || off + n > sizeof hx_notice_flash) {
        return -1;
    }
    if (off == 0u) {
        memset(hx_notice_flash, 0xFF, sizeof hx_notice_flash); /* erase */
    }
    memcpy(hx_notice_flash + off, data, n);
    hx_notice_writes++;
    return 0;
}

static const ohacp_dev_port_t port = {now_ms, random_bytes, load, save, prompt, NULL, battery,
                                      now_us, lock, unlock, NULL, fl_read, fl_prog, fl_erase,
                                      set_load, set_store, noise_apply, NULL, NULL, NULL, NULL, NULL, NULL};
static const ohacp_dev_port_t port_noflash = {now_ms, random_bytes, load, save, prompt, NULL,
                                              battery, now_us, lock, unlock, NULL, NULL, NULL, NULL,
                                              set_load, set_store, noise_apply, NULL, NULL, NULL, NULL, NULL, NULL};

uint16_t hx_spool_bytes;
uint32_t hx_features;
int hx_no_noise_hook;
#if OHACP_CFG_NOISE_CONTROL && OHACP_CFG_ANC_ENGINE
const ohacp_anc_params_t *hx_anc_params;
uint8_t hx_anc_count;
const uint8_t hx_design_key[16] = {0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
                                   0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f};
#endif

void hx_reboot(void)
{
    ohacp_dev_cfg_t cfg;
    memset(&cfg, 0, sizeof cfg);
    memcpy(cfg.device_id, "\xa1\xa2\xa3\xa4\xa5\xa6\xa7\xa8", 8);
    cfg.features = hx_features != 0u ? hx_features
                                     : OHACP_FEAT_CALL_DUAL | OHACP_FEAT_CALL_MIX |
                                           OHACP_FEAT_CALL_UPLINK | OHACP_FEAT_CALL_DOWNLINK;
    cfg.caps = &hx_caps;
    cfg.spool_bytes = hx_spool_bytes;
#if OHACP_CFG_CAPS_PAGE
    {
        static uint8_t page[256];
        ohacp_wr_t w;
        ohacp_wr_init(&w, page, sizeof page); /* what tools/caps-page generates at build time */
        ohacp_caps_write_page(&w, 0, 0, &hx_caps);
        ohacp_caps_write_settings(&w, &hx_caps);
        cfg.caps_page = page;
        cfg.caps_page_len = (uint16_t)w.pos;
    }
#endif
    cfg.flash_sectors = hx_flash_sectors;
    cfg.flash_sector_size = HX_FLASH_SECTOR;
    cfg.flash_prog_unit = HX_FLASH_UNIT;
#if OHACP_CFG_NOISE_CONTROL && OHACP_CFG_ANC_ENGINE
    cfg.anc_params = hx_anc_params;
    cfg.anc_count = hx_anc_count;
    cfg.anc_rate_hz = 48000;
#if OHACP_CFG_ANC_DEBUG
    cfg.anc_design_key = hx_design_key;
#endif
#endif
#if OHACP_CFG_RECORDING_NOTICE
    cfg.notice_builtin = hx_notice_builtin;
    cfg.notice_builtin_len = hx_notice_builtin_len;
    cfg.notice_builtin_lang = "en";
#endif
    {
        ohacp_dev_port_t p = hx_flash_sectors > 0u ? port : port_noflash;
        if (hx_no_noise_hook) {
            p.noise_apply = NULL; /* the OpenANC engine (if built) provides the modes */
        }
        if (hx_notice_port) {
            p.notice_read = notice_read;
            p.notice_write = notice_write;
        }
        CHECK(ohacp_dev_init(&hx_dev, &cfg, &p) == 0);
    }
}

void hx_reset(void)
{
    memset(store, 0, sizeof store);
    memset(store_used, 0, sizeof store_used);
    hx_store_fail = 0;
    hx_store_writes = 0;
    memset(hx_flash, 0xFF, sizeof hx_flash);
    hx_setting_len = -1;
    hx_setting_writes = 0;
    hx_noise_setting_len = -1;
    hx_notice_setting_len = -1;
    hx_id_setting_len = -1;
    hx_id_writes = 0;
    memset(hx_notice_flash, 0xFF, sizeof hx_notice_flash);
    hx_notice_writes = 0;
    hx_notice_reads = 0;
    hx_notice_read_fail = 0;
    hx_noise_applies = 0;
    hx_noise_fail = 0;
    hx_flash_erases = 0;
    hx_flash_progs = 0;
    hx_flash_fail = 0;
    hx_prompt = 0;
    hx_now = ohacp_test_clock(1000);
    ohacp_caps_init(&hx_caps);
    strcpy(hx_caps.brand, "SIM");
    strcpy(hx_caps.model, "SIM-TWS");
    hx_caps.has_link_budget = 1;
    hx_caps.call_kbps = 96;
    hx_caps.idle_kbps = 600;
    hx_caps.bind_slots = OHACP_CFG_BIND_SLOTS;
    hx_reboot();
}

void hx_connect(uint16_t att_mtu)
{
    mtu = att_mtu;
    ohacp_dev_connected(&hx_dev, att_mtu);
}

void hx_send(const uint8_t *msg, size_t len, uint8_t tag)
{
    ohacp_frag_t f;
    uint8_t pkt[600];
    size_t n;
    ohacp_frag_init(&f, OHACP_CH_CONTROL, msg, len);
    while ((n = ohacp_frag_next(&f, tag, pkt, (size_t)mtu - 3u)) > 0u) {
        ohacp_dev_on_rx(&hx_dev, pkt, n);
    }
}

size_t hx_recv(hx_msg_t *out, size_t max)
{
    static uint8_t bufs[3][HX_MSG_MAX];
    ohacp_reasm_slot_t slots[3];
    ohacp_reasm_t r;
    ohacp_msg_view_t v;
    uint8_t pkt[600];
    size_t n, count = 0;
    unsigned i;
    for (i = 0; i < 3u; i++) {
        slots[i].buf = bufs[i];
        slots[i].cap = HX_MSG_MAX;
    }
    ohacp_reasm_init(&r, OHACP_REASM_FROM_DEVICE, slots, 3);
    while ((n = ohacp_dev_tx_next(&hx_dev, pkt, sizeof pkt)) > 0u) {
        CHECK(n <= (size_t)mtu - 3u);
        if (ohacp_reasm_push(&r, pkt, n, &v) == OHACP_REASM_COMPLETE && count < max) {
            memcpy(out[count].data, v.data, v.len);
            out[count].len = v.len;
            count++;
        }
    }
    return count;
}
