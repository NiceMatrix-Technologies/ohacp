/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* ohacp-periph core: device core on the host, platform port, link and call events. */
#include "periph.h"
#include "periph_pair.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "ohacp/ohacp_registry.h"

void periph_logf(const periph_t *p, const char *fmt, ...)
{
    char line[PERIPH_LINE_MAX];
    va_list ap;
    va_start(ap, fmt);
    (void)vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    if (p->cfg.log != NULL) {
        p->cfg.log(p->cfg.user, line);
    }
}

/* ---- platform port ---- */

static uint32_t port_now_ms(void *user)
{
    return ((periph_t *)user)->now_ms;
}

static void port_random(void *user, uint8_t *out, size_t n)
{
    periph_t *p = user;
    p->cfg.random(p->cfg.user, out, n);
}

static int port_load(void *user, uint8_t slot, uint8_t rec[OHACP_BINDING_REC_LEN])
{
    periph_t *p = user;
    if (slot >= OHACP_CFG_BIND_SLOTS || !p->bound[slot]) {
        return -1;
    }
    memcpy(rec, p->bindings[slot], OHACP_BINDING_REC_LEN);
    return 0;
}

static int port_store(void *user, uint8_t slot, const uint8_t *rec)
{
    periph_t *p = user;
    if (slot >= OHACP_CFG_BIND_SLOTS) {
        return -1;
    }
    p->bound[slot] = rec != NULL;
    memset(p->bindings[slot], 0, OHACP_BINDING_REC_LEN);
    if (rec != NULL) {
        memcpy(p->bindings[slot], rec, OHACP_BINDING_REC_LEN);
    }
    return periph_state_save(p);
}

static void port_prompt(void *user, int active)
{
    periph_t *p = user;
    if (active) {
        periph_logf(p, "* Binding requested: type 'accept' or 'reject' (the wearer's button)");
    } else {
        periph_logf(p, "* Binding prompt closed");
    }
}

static void port_tx_ready(void *user)
{
    periph_t *p = user;
    if (p->cfg.tx_ready != NULL) {
        p->cfg.tx_ready(p->cfg.user);
    }
}

static uint8_t port_battery(void *user)
{
#if OHACP_CFG_SETTINGS
    const ohacp_device_state_t *s = &((const periph_t *)user)->own_state; /* the lower of the earbuds */
    return s->part[1].level < s->part[0].level ? s->part[1].level : s->part[0].level;
#else
    (void)user;
    return 80;
#endif
}

static const char *listen_name(uint8_t listen)
{
    return listen == OHACP_LISTEN_ANC ? "ANC" : listen == OHACP_LISTEN_TRANSPARENCY ? "transparency" : "off";
}

/* The chip's listening mode (spec 3.10): the emulator only shows it. */
static int port_noise_apply(void *user, uint8_t listen, uint8_t level)
{
    periph_t *p = user;
    p->listen = listen;
    p->level = level;
    periph_logf(p, "* Listening mode: %s%s%u", listen_name(listen), level ? ", level " : "", level ? (unsigned)level : 0u);
    return 0;
}

void periph_listen(periph_t *p, uint8_t listen)
{
    p->listen = listen;
    p->level = 0;
    ohacp_dev_noise_local(&p->dev, listen, 0);
    periph_logf(p, "* Listening mode on the earphone: %s", listen_name(listen));
}

/* ---- life cycle ---- */

static void caps_init(periph_t *p)
{
    ohacp_caps_t *c = &p->caps;
    ohacp_caps_init(c);
    (void)snprintf(c->brand, sizeof c->brand, "OHACP");
    (void)snprintf(c->model, sizeof c->model, "OHACP-EMU");
    (void)snprintf(c->fw_version, sizeof c->fw_version, "emulator");
    (void)snprintf(c->chip, sizeof c->chip, "host");
    c->ncodecs = 1;
    c->codecs[0] = (ohacp_codec_cap_t){OHACP_CODEC_IMA_ADPCM,
                                       (1u << OHACP_RATE_8000) | (1u << OHACP_RATE_16000),
                                       (1u << OHACP_LAYOUT_UPLINK) | (1u << OHACP_LAYOUT_DOWNLINK) |
                                           (1u << OHACP_LAYOUT_DUAL) | (1u << OHACP_LAYOUT_MIX),
                                       (1u << OHACP_DUR_10MS) | (1u << OHACP_DUR_20MS) |
                                           (OHACP_CFG_ENC_FRAME_MAX >= 324 ? 1u << OHACP_DUR_40MS : 0u),
                                       0, 0, 0};
    if (p->cfg.spool_bytes > 0u) {
        c->has_buffer = 1;
        c->ram_bytes = OHACP_CFG_AUDIO_RING_BYTES;
        c->spool_bytes = p->cfg.spool_bytes;
    }
    if (p->flash_sectors > 0u) {
        c->has_buffer = 1;
        c->archive_bytes = (uint32_t)(p->flash_sectors - 2u) * p->flash_sector;
    }
    c->has_link_budget = p->cfg.call_kbps > 0u;
    c->call_kbps = p->cfg.call_kbps;
    c->bind_slots = OHACP_CFG_BIND_SLOTS;
    c->has_noise = 1; /* ANC and transparency, shown on the console */
    c->noise.modes = OHACP_NOISECAP_ANC | OHACP_NOISECAP_TRANSPARENCY;
    c->noise.anc_levels = 3;
    c->noise.transparency_levels = 2;
#if OHACP_CFG_ANC_DEBUG
    periph_anc_caps(p);
#endif
    periph_notice_caps(p);
#if OHACP_CFG_SETTINGS
    periph_settings_caps(p);
#endif
}

int periph_core_init(periph_t *p)
{
    static const ohacp_dev_port_t port_template = {
        port_now_ms, port_random, port_load, port_store, port_prompt, port_tx_ready,
        port_battery, NULL, NULL, NULL, NULL, NULL, NULL, NULL, periph_setting_load,
        periph_setting_store, port_noise_apply, periph_notice_read, periph_notice_write,
        periph_pair_send,
#if OHACP_CFG_SETTINGS
        periph_own_get, periph_own_set, periph_action
#else
        NULL, NULL, NULL
#endif
    };
    ohacp_dev_port_t port = port_template;
    ohacp_dev_cfg_t dc;
    memset(&dc, 0, sizeof dc);
    memcpy(dc.device_id, p->device_id, sizeof dc.device_id);
    dc.component = p->cfg.component;
    dc.features = OHACP_FEAT_CALL_UPLINK | OHACP_FEAT_CALL_DOWNLINK | OHACP_FEAT_CALL_DUAL |
                  OHACP_FEAT_CALL_MIX | OHACP_FEAT_TIME_ANCHOR | OHACP_FEAT_MULTI_SESSION | OHACP_FEAT_NOISE_CONTROL |
                  OHACP_FEAT_RECORDING_NOTICE | (OHACP_CFG_CALL_NUMBER ? OHACP_FEAT_CALL_NUMBER : 0u) |
                  (OHACP_CFG_SETTINGS ? OHACP_FEAT_SETTINGS | OHACP_FEAT_DEVICE_STATE : 0u);
    if (p->cfg.spool_bytes > 0u) {
        dc.features |= OHACP_FEAT_SPOOL | OHACP_FEAT_SPOOL_VOLATILE | OHACP_FEAT_AUTO_CAPTURE;
    }
    if (p->flash_sectors > 0u && p->cfg.spool_bytes > 0u) { /* ARCHIVE buffers in the store */
        dc.features |= OHACP_FEAT_OFFLINE;
        dc.flash_sectors = p->flash_sectors;
        dc.flash_sector_size = p->flash_sector;
        dc.flash_prog_unit = 4;
        port.flash_read = periph_flash_read;
        port.flash_prog = periph_flash_prog;
        port.flash_erase = periph_flash_erase;
    }
    dc.caps = &p->caps;
#if OHACP_CFG_CAPS_PAGE
    {
        ohacp_wr_t w;
        ohacp_wr_init(&w, p->caps_page, sizeof p->caps_page);
        ohacp_caps_write_page(&w, 0, 0, &p->caps);
        ohacp_caps_write_settings(&w, &p->caps);
        if (w.err) {
            return -1;
        }
        dc.caps_page = p->caps_page;
        dc.caps_page_len = (uint16_t)w.pos;
    }
#endif
    dc.spool_bytes = p->cfg.spool_bytes;
#if OHACP_CFG_ANC_DEBUG
    periph_anc_cfg(&dc, &port);
#endif
    port.user = p;
    if (ohacp_dev_init(&p->dev, &dc, &port) != 0) {
        return -1;
    }
#if OHACP_CFG_SETTINGS
    periph_settings_start(p);
#endif
    return 0;
}

int periph_init(periph_t *p, const periph_cfg_t *cfg, uint32_t now_ms)
{
    memset(p, 0, sizeof *p);
    p->noise_setting_len = -1;
    p->cfg = *cfg;
    p->now_ms = now_ms;
#if OHACP_CFG_SPOOL_BYTES < 65535
    if (p->cfg.spool_bytes > OHACP_CFG_SPOOL_BYTES) {
        p->cfg.spool_bytes = OHACP_CFG_SPOOL_BYTES;
    }
#endif
    if (periph_state_load(p) != 0) {
        p->cfg.random(p->cfg.user, p->device_id, sizeof p->device_id);
        memset(p->bound, 0, sizeof p->bound);
        p->setting_len = -1;
        p->tws_setting_len = -1;
        p->id_setting_len = -1;
    }
    if (p->cfg.device_id != NULL) {
        memcpy(p->device_id, p->cfg.device_id, sizeof p->device_id);
    }
    if (periph_state_save(p) != 0) {
        periph_logf(p, "! Cannot write %s", p->cfg.state_path);
        return -1;
    }
    if (periph_flash_open(p) != 0) {
        periph_logf(p, "! Cannot use flash image %s", p->cfg.flash_path ? p->cfg.flash_path : "");
        periph_flash_close(p);
        return -1;
    }
    caps_init(p);
#if OHACP_CFG_SETTINGS
    periph_settings_init(p);
#endif
    return periph_core_init(p);
}

void periph_close(periph_t *p)
{
    periph_flash_close(p);
}

void periph_info(const periph_t *p, uint8_t out[OHACP_INFO_LEN])
{
    ohacp_dev_info(&p->dev, out);
}

void periph_link_up(periph_t *p, uint16_t att_mtu, uint32_t now_ms)
{
    p->now_ms = now_ms;
    p->connected = 1;
    p->mtu = att_mtu;
    ohacp_dev_connected(&p->dev, att_mtu);
    periph_logf(p, "* Connected, ATT MTU %u", (unsigned)att_mtu);
}

void periph_link_down(periph_t *p, uint32_t now_ms)
{
    p->now_ms = now_ms;
    if (p->connected) {
        p->connected = 0;
        ohacp_dev_disconnected(&p->dev);
        periph_logf(p, "* Disconnected");
    }
}

void periph_rx(periph_t *p, const uint8_t *pkt, size_t len, uint32_t now_ms)
{
    p->now_ms = now_ms;
    p->rx_pkts++;
    ohacp_dev_on_rx(&p->dev, pkt, len);
}

/* Any clock value may come first (the uptime of a Mac that runs for weeks exceeds 2^31 ms). */
int periph_stalled(periph_t *p, uint32_t now_ms)
{
    if ((uint32_t)(now_ms - p->stall_from_ms) >= p->stall_ms) {
        p->stall_ms = 0;
    }
    return p->stall_ms != 0u;
}

size_t periph_tx_next(periph_t *p, uint8_t *out, size_t cap, uint32_t now_ms)
{
    size_t n;
    p->now_ms = now_ms;
    if (!p->connected || periph_stalled(p, now_ms)) {
        return 0;
    }
    n = ohacp_dev_tx_next(&p->dev, out, cap);
    if (n > 0u) {
        p->tx_pkts++;
        p->tx_bytes += (uint32_t)n;
    }
    return n;
}

void periph_set_call(periph_t *p, uint8_t state, uint8_t route, uint8_t sco)
{
    p->call_state = state;
    p->route = route;
    p->sco = sco;
    ohacp_dev_set_call_state(&p->dev, state, route, sco);
}
