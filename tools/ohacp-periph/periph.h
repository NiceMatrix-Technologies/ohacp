/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * ohacp-periph: an earphone emulator for App SDK development without hardware. It runs the real
 * device core (firmware/) on a computer, feeds it synthetic call audio and simulated call
 * events, and keeps bindings in a file. This portable part has no BLE code: a platform shell
 * (periph_mac.m on macOS) owns the GATT server and calls the functions below, all from one
 * thread. It is a development tool, not firmware: it uses stdio and libm.
 */
#ifndef OHACP_PERIPH_H
#define OHACP_PERIPH_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "ohacp/ohacp_dev.h"

#define PERIPH_LINE_MAX 160u
#define PERIPH_SETTING_MAX 64u

struct periph_pair; /* periph_pair.h */

typedef struct {
    const char *state_path;     /* binding store and device identity; NULL keeps them in memory */
    uint16_t spool_bytes;       /* RAM retention store; 0 = LIVE only (no SPOOL feature bits) */
    uint16_t call_kbps;         /* LINK_BUDGET to declare; 0 = not measured */
    void (*random)(void *user, uint8_t *out, size_t n); /* secure random bytes */
    void (*log)(void *user, const char *line);          /* one line of console output */
    void (*tx_ready)(void *user);                       /* schedule a TX pump (may be NULL) */
    void *user;
    uint32_t flash_kib;         /* simulated NOR flash for ARCHIVE; 0 = none (no OFFLINE) */
    const char *flash_path;     /* flash image file; NULL keeps it in memory */
    uint8_t component;          /* OHACP_COMPONENT_*: single, or an earbud of a pair */
    const uint8_t *device_id;   /* identity instead of a random one; NULL: from the state file */
#if OHACP_CFG_ANC_DEBUG
    /* One sample period of the low-latency path at 48 kHz: what the ANC microphones get while the speaker
     * put out `speaker` the period before. NULL: silence. */
    void (*ear)(void *user, int16_t speaker, int16_t *ref, int16_t *err);
#endif
} periph_cfg_t;

typedef struct {
    periph_cfg_t cfg;
    ohacp_dev_t dev;
    ohacp_caps_t caps;
#if OHACP_CFG_CAPS_PAGE
    uint8_t caps_page[256];              /* what tools/caps-page generates at build time */
#endif
    uint8_t device_id[8];
    uint8_t bindings[OHACP_CFG_BIND_SLOTS][OHACP_BINDING_REC_LEN];
    uint8_t bound[OHACP_CFG_BIND_SLOTS];
    uint8_t setting[PERIPH_SETTING_MAX]; /* capture policy (state file v2) */
    int setting_len;                     /* <0: none */
    uint8_t tws_setting[16];             /* change counts of a pair (state file v3) */
    int tws_setting_len;                 /* <0: none */
    uint8_t id_setting[8];               /* recording identifiers (state file v4) */
    int id_setting_len;                  /* <0: none */
    struct periph_pair *pair;            /* the other earbud, or NULL */
    uint8_t noise_setting[4];            /* noise control (memory only, not in the state file) */
    int noise_setting_len;               /* <0: none */
    uint8_t listen, level;               /* the emulated listening mode (spec 3.10) */
    uint8_t notice_setting[64];          /* call recording notice (memory only, periph_notice.c) */
    int notice_setting_len;              /* <0: none */
#if OHACP_CFG_SETTINGS
#define PERIPH_OWN_N 11u                 /* ids 0-10 */
    uint8_t own[PERIPH_OWN_N][OHACP_SETTING_VALUE_MAX]; /* the device's own settings (periph_settings.c) */
    uint8_t own_len[PERIPH_OWN_N];
    ohacp_device_state_t own_state;
#endif
    uint8_t notice_shown;                /* this notice result is on the console */
    uint8_t notice_audio[OHACP_CFG_NOTICE_MAX_MS / 20u * 84u];
    uint32_t now_ms;
    /* synthetic audio: samples generated per source, from the start of capture */
    uint32_t cap_start_ms[4];
    uint32_t cap_samples[4];
    uint32_t cap_rate[4];
    uint8_t cap_on[4];
    /* simulated BLE stall: no TX and no poll for stall_ms from this time */
    uint32_t stall_from_ms;
    uint32_t stall_ms;
    /* link and statistics */
    uint8_t connected;
    uint16_t mtu;
    uint32_t tx_pkts, tx_bytes, rx_pkts;
#if OHACP_CFG_ANC_DEBUG
    uint32_t ear_ms;                     /* the low-latency path ran up to here */
    int16_t speaker;
#endif
    uint8_t last_rec_state;
    uint32_t last_rec_id;
    uint8_t call_state, route, sco;
    /* simulated flash (periph_flash.c) */
    uint8_t *flash_mem;
    FILE *flash_file;
    uint32_t flash_size, flash_sector;
    uint16_t flash_sectors;
} periph_t;

/* Loads (or creates) the state file and starts the device core. 0 on success. */
int periph_init(periph_t *p, const periph_cfg_t *cfg, uint32_t now_ms);
/* Starts the device core again on what is stored in *p (a restart of the earphone). */
int periph_core_init(periph_t *p);
/* Releases the simulated flash (the image file stays). */
void periph_close(periph_t *p);

/* GATT side. */
void periph_info(const periph_t *p, uint8_t out[OHACP_INFO_LEN]);
void periph_link_up(periph_t *p, uint16_t att_mtu, uint32_t now_ms);
void periph_link_down(periph_t *p, uint32_t now_ms);
void periph_rx(periph_t *p, const uint8_t *pkt, size_t len, uint32_t now_ms);
/* During a simulated stall ("stall <ms>" on the console). */
int periph_stalled(periph_t *p, uint32_t now_ms);
/* Next notification for TX, or 0 (nothing pending, or a simulated stall). */
size_t periph_tx_next(periph_t *p, uint8_t *out, size_t cap, uint32_t now_ms);

/* Every ~10 ms: captures the synthetic audio that is due, runs timers, reports state changes. */
void periph_tick(periph_t *p, uint32_t now_ms);

/* One console command line (see periph_cmd.c, "help"). Returns 1 for "quit", else 0. */
int periph_command(periph_t *p, const char *line, uint32_t now_ms);

/* Writes a formatted line through cfg.log. */
void periph_logf(const periph_t *p, const char *fmt, ...);

/* periph_settings.c: the device's own settings, state and actions. command returns 1 if it was one. */
#if OHACP_CFG_SETTINGS
void periph_settings_init(periph_t *p);
void periph_settings_caps(periph_t *p);
void periph_settings_start(periph_t *p);
int periph_own_get(void *user, uint8_t id, uint8_t *buf, uint8_t cap);
int periph_own_set(void *user, uint8_t id, const uint8_t *val, uint8_t len);
int periph_action(void *user, uint8_t action, uint8_t arg);
#endif
int periph_settings_command(periph_t *p, const char *cmd, const char *arg, const char *rest);

/* Internal, shared by periph.c and periph_cmd.c. */
void periph_set_call(periph_t *p, uint8_t state, uint8_t route, uint8_t sco);
/* State file (periph_state.c): 0 on success; load fails when the file is missing or invalid. */
int periph_state_save(periph_t *p);
int periph_state_load(periph_t *p);
/* The wearer changed the listening mode on the earphone (console). */
void periph_listen(periph_t *p, uint8_t listen);
int periph_setting_load(void *user, uint8_t key, uint8_t *buf, uint16_t cap);
int periph_setting_store(void *user, uint8_t key, const uint8_t *data, uint16_t len);
/* Simulated NOR flash (periph_flash.c): 0 on success (also when cfg.flash_kib is 0). */
int periph_flash_open(periph_t *p);
void periph_flash_close(periph_t *p);
int periph_flash_read(void *user, uint32_t addr, uint8_t *buf, uint16_t n);
int periph_flash_prog(void *user, uint32_t addr, const uint8_t *data, uint16_t n);
int periph_flash_erase(void *user, uint16_t sector);

/* Development firmware with ANC debugging (periph_anc.c, spec 3.13). */
#if OHACP_CFG_ANC_DEBUG
extern const uint8_t periph_design_key[16];
void periph_anc_caps(periph_t *p);
void periph_anc_cfg(ohacp_dev_cfg_t *dc, ohacp_dev_port_t *port);
void periph_anc_tick(periph_t *p);
#endif

/* Call recording notice (periph_notice.c). */
void periph_notice_caps(periph_t *p);
int periph_notice_read(void *user, uint32_t off, uint8_t *buf, uint16_t n);
int periph_notice_write(void *user, uint32_t off, const uint8_t *data, uint16_t n);
int periph_notice_setting(periph_t *p, uint8_t *buf, uint16_t cap);
int periph_notice_setting_store(periph_t *p, const uint8_t *data, uint16_t len);
void periph_notice_tick(periph_t *p);

/* Synthetic call audio (periph_audio.c): n samples of a source from sample index first. */
void periph_audio(uint8_t source, uint32_t rate_hz, uint32_t first, int16_t *out, size_t n);

#endif /* OHACP_PERIPH_H */
