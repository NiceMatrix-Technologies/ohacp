/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * OHACP device core: the earphone side of the protocol. Portable C99, no allocation, no global
 * state; every buffer lives in ohacp_dev_t (sized by ohacp_config.h).
 *
 * Integration (all calls from the same task, or serialised by the caller):
 *   - BLE RX characteristic written      -> ohacp_dev_on_rx()
 *   - BLE stack can take a notification  -> ohacp_dev_tx_next() until it returns 0
 *   - periodic tick (every 10-100 ms)    -> ohacp_dev_poll()
 *   - user confirms or rejects binding   -> ohacp_dev_bind_confirm()
 *   - call state changes                 -> ohacp_dev_set_call_state()
 *   - audio task, while capture is needed -> ohacp_dev_capture_pcm() / ohacp_dev_capture_frame()
 * None of these block. The capture calls only copy (and, for IMA ADPCM, encode a few dozen
 * integer operations per sample); if the audio task and the BLE task differ, provide
 * lock / unlock (a short critical section) in the port.
 */
#ifndef OHACP_DEV_H
#define OHACP_DEV_H

#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_crypto.h"
#include "ohacp/ohacp_link.h"
#include "ohacp/ohacp_msg_caps.h"
#include "ohacp/ohacp_msg_recording.h"
#include "ohacp/ohacp_msg_session.h"
#include "ohacp/ohacp_msg_settings.h"
#include "ohacp/ohacp_dev_noise.h"
#include "ohacp/ohacp_dev_notice.h"
#include "ohacp/ohacp_dev_rec.h"
#include "ohacp/ohacp_dev_debug.h"
#include "ohacp/ohacp_dev_tws.h"
#include "ohacp_config.h"

/* Persistent binding record: used u8, binding_id u8, permissions u8, reserved u8, key[16]. */
#define OHACP_BINDING_REC_LEN 20u

typedef struct {
    uint32_t (*now_ms)(void *user);
    /* Must fill out with cryptographically secure random bytes. */
    void (*random)(void *user, uint8_t *out, size_t n);
    /*
     * Binding storage (non-volatile; TWS firmware keeps both earbuds in sync, spec 2.2).
     * load returns 0 and fills rec, or non-zero if the slot is empty or unreadable.
     * store writes rec, or erases the slot when rec is NULL; returns 0 on success.
     * Called only on binding changes, never per connection.
     */
    int (*binding_load)(void *user, uint8_t slot, uint8_t rec[OHACP_BINDING_REC_LEN]);
    int (*binding_store)(void *user, uint8_t slot, const uint8_t *rec);
    /* Starts (active = 1) or stops (0) asking the wearer for physical confirmation. */
    void (*bind_prompt)(void *user, int active);
    /* Optional: data was queued; the BLE layer should call ohacp_dev_tx_next() soon (schedule
     * it: do not call back into OHACP from inside this callback). May be NULL. */
    void (*tx_ready)(void *user);
    /* Optional: battery percentage, 0xFF if unknown. May be NULL. */
    uint8_t (*battery_pct)(void *user);
    /* Optional: device time in microseconds (spec 4.8); NULL uses now_ms * 1000. */
    uint64_t (*now_us)(void *user);
    /* Optional: critical section around the few shared updates between capture and BLE task. */
    void (*lock)(void *user);
    void (*unlock)(void *user);
    void *user;
    /*
     * Optional flash callbacks for offline recording (ARCHIVE, ADR-0010). All three NULL (the
     * default) disables ARCHIVE even when OHACP_CFG_ARCHIVE is on; declaring OFFLINE in
     * features requires them plus OHACP_CFG_ARCHIVE. Semantics match ohacp_archive_port_t.
     */
    int (*flash_read)(void *user, uint32_t addr, uint8_t *buf, uint16_t n);
    int (*flash_prog)(void *user, uint32_t addr, const uint8_t *data, uint16_t n);
    int (*flash_erase)(void *user, uint16_t sector);
    /*
     * Persistent device settings (key OHACP_SETTING_*), a few dozen bytes each, written when a
     * client changes them; the recording identifiers when the phone rings, about once in ten
     * calls and at most once per restart. load copies the stored value into buf and returns its
     * length, or <0 if there is none; store returns 0 on success. A device with any persistent
     * storage must provide them (spec 5.1: identifiers are counted, not random). Keep them through
     * a factory reset: ohacp_dev_factory_reset() clears what has to be cleared. Both NULL: no
     * AUTO_CAPTURE, random recording identifiers.
     */
    int (*setting_load)(void *user, uint8_t key, uint8_t *buf, uint16_t cap);
    int (*setting_store)(void *user, uint8_t key, const uint8_t *data, uint16_t len);
    /*
     * Optional (OHACP_CFG_NOISE_CONTROL): switch the chip's listening mode, listen = OHACP_LISTEN_*
     * and level as in SET_NOISE_CONTROL (0 = default). Ramp the change, never interrupt audio.
     * Returns 0 when applied. NULL: no ANC or transparency on this device.
     */
    int (*noise_apply)(void *user, uint8_t listen, uint8_t level);
    /*
     * Optional (OHACP_CFG_RECORDING_NOTICE): storage of the call recording notice audio written by
     * the app, up to OHACP_CFG_NOTICE_MAX_MS (8 kHz IMA ADPCM, 4.2 KB per second). write is called
     * with off rising from 0 in one WRITE_NOTICE_AUDIO sequence, never during a call: erase the
     * area when off == 0. read is called from ohacp_dev_poll (BLE task), 84 bytes at a time.
     * Both return 0 on success. NULL: only cfg.notice_builtin (or no notice).
     */
    int (*notice_read)(void *user, uint32_t off, uint8_t *buf, uint16_t n);
    int (*notice_write)(void *user, uint32_t off, const uint8_t *data, uint16_t n);
    /*
     * Optional (OHACP_CFG_TWS, ohacp_dev_tws.h): sends one message (at most OHACP_DEV_TWS_MSG_MAX
     * bytes, copied) to the other earbud, where it goes to ohacp_dev_tws_receive(). Reliable, in
     * order, over an ENCRYPTED link: messages carry binding keys. Must not block; returns 0 when
     * taken, non-zero to be asked again later. About one 80-byte message per second while recording.
     */
    int (*tws_send)(void *user, const uint8_t *msg, uint16_t len);
    /*
     * Optional (OHACP_CFG_SETTINGS, spec 3.11): the device's own settings, for every id declared with
     * SETTING_CAP. get copies the current value into buf and returns its length (<0: not readable
     * now); set stores and applies a value that was checked against what is declared, 0 on success.
     * Formats: ohacp_msg_settings.h. A change must not interrupt audio; a setting that needs the phone
     * link to be set up again takes effect when there is no call. Changes on the device itself
     * (buttons) are reported with ohacp_dev_setting_changed(). Factory reset: the platform's own.
     */
    int (*dev_setting_get)(void *user, uint8_t id, uint8_t *buf, uint8_t cap);
    int (*dev_setting_set)(void *user, uint8_t id, const uint8_t *val, uint8_t len);
    /*
     * Optional (OHACP_CFG_SETTINGS, spec 3.12): carries out an action, 0 on success. OHACP_ACTION_FIND:
     * arg = OHACP_PART_* that should sound (from quiet to loud), 0 = stop; stop by itself after a
     * minute, in a call, or when the earbud is put on. OHACP_ACTION_FACTORY_RESET: the platform's
     * reset (pairing, its settings), after ohacp_dev_factory_reset() has run and the answer was sent.
     */
    int (*dev_action)(void *user, uint8_t action, uint8_t arg);
} ohacp_dev_port_t;

#define OHACP_SETTING_CAPTURE_POLICY 1u /* at most 53 bytes */
#define OHACP_SETTING_NOISE          2u /* 4 bytes */
#define OHACP_SETTING_NOTICE         3u /* 46 bytes */
#define OHACP_SETTING_TWS            4u /* 11 bytes (OHACP_CFG_TWS): each earbud keeps its own */
#define OHACP_SETTING_RECORDING_ID   5u /* 5 bytes; each earbud keeps its own */

typedef struct {
    uint8_t device_id[8];      /* stable random identifier of the logical device (spec 2.3) */
    uint8_t component;         /* OHACP_COMPONENT_* */
    uint32_t features;         /* OHACP_FEAT_* actually verified on this firmware */
    const ohacp_caps_t *caps;   /* GET_CAPABILITIES content; must outlive the device */
    /* Retention store bytes to use: 0 (or more than OHACP_CFG_SPOOL_BYTES) = all of it. Lets one
     * build run with a smaller store (simulations, products sharing a firmware image); declare
     * the same value in BUFFER_CAP.spool_bytes. */
    uint16_t spool_bytes;
    /*
     * ARCHIVE flash geometry (ADR-0010 §1), ignored unless port.flash_read/prog/erase are all
     * set and OHACP_CFG_ARCHIVE is on. flash_sectors includes the 2 superblock sectors, <= 250
     * and <= OHACP_CFG_ARCHIVE_MAX_SECTORS; flash_sector_size is a multiple of flash_prog_unit;
     * flash_prog_unit is 1-16. 0 sectors keeps ARCHIVE unavailable even with the callbacks set.
     */
    uint16_t flash_sectors;
    uint32_t flash_sector_size;
    uint8_t flash_prog_unit;
    /*
     * OHACP_CFG_CAPS_PAGE only: the GET_CAPABILITIES page 0 body, generated at build time from
     * the same capabilities as `caps` (tools/caps-page), so the TLV writer is not linked.
     */
    const uint8_t *caps_page;
    uint16_t caps_page_len;
#if OHACP_CFG_NOISE_CONTROL && OHACP_CFG_ANC_ENGINE
    /* OpenANC engine parameters (compiled in; only development firmware also takes some over the air,
     * into RAM): one set per level of each mode, level 1 first; count 0 = mode not offered. Declare the same counts in NOISE_CAP. */
    const ohacp_anc_params_t *anc_params;
    uint8_t anc_count;
    const ohacp_anc_params_t *transparency_params;
    uint8_t transparency_count;
    uint32_t anc_rate_hz;      /* sample rate of the low-latency path (0: 48 kHz) */
#if OHACP_CFG_ANC_DEBUG
    const uint8_t *anc_design_key; /* 16 bytes, one key per project: signs ANC_LOAD (spec 3.13) */
#endif
#endif
#if OHACP_CFG_RECORDING_NOTICE
    /* Optional notice built into the firmware (spec 5.11 BUILTIN), used while the app has not
     * written one: notice audio frames (8 kHz IMA ADPCM, 84 bytes per 20 ms) and its language tag. */
    const uint8_t *notice_builtin;
    uint32_t notice_builtin_len;
    const char *notice_builtin_lang;
#endif
} ohacp_dev_cfg_t;

/* ---- Device state (opaque: only for static allocation by the integrator) ---- */

typedef struct {
    uint8_t used;
    uint8_t binding_id;
    uint8_t permissions;
    uint8_t key[16];
} ohacp_dev_binding_t;

typedef struct {
    uint8_t active;
    uint8_t id;            /* session number on the wire */
    uint8_t slot;          /* binding slot */
    uint8_t permissions;
    uint8_t fails;         /* consecutive request authentication failures */
    uint32_t last;         /* last accepted request counter */
    ohacp_aes128_t sk;
} ohacp_dev_session_t;

typedef struct {
    ohacp_dev_cfg_t cfg;
    ohacp_dev_port_t port;
    uint8_t connected;
    uint16_t att_mtu;
    /* receive */
    ohacp_reasm_t reasm;
    ohacp_reasm_slot_t rx_slots[OHACP_CFG_RX_SLOTS];
    uint8_t rx_buf[OHACP_CFG_RX_SLOTS][OHACP_CFG_RX_MSG_MAX];
    uint32_t unauth_window_ms;
    uint8_t unauth_count;
    /* control transmit queue: [len u16][message] ... */
    uint8_t ctlq[OHACP_CFG_CTL_TXQ_BYTES];
    uint16_t ctlq_len;
    ohacp_frag_t frag;
    uint8_t frag_active;
    uint8_t lseq;
    /* security */
    ohacp_dev_binding_t bindings[OHACP_CFG_BIND_SLOTS];
    ohacp_dev_session_t sessions[OHACP_CFG_MAX_SESSIONS];
    uint8_t next_session;
    uint8_t chal_valid, chal_binding, chal_slot;
    uint8_t nonce_c[8], nonce_d[8];
    uint8_t auth_fails;
    uint8_t locked;
    uint32_t lock_until_ms;
    uint8_t bind_active;
    uint8_t bind_permissions;
    uint32_t bind_deadline_ms;
    uint8_t bind_key[16];
    /* status */
    ohacp_call_state_t call;
    int64_t utc_offset_us;     /* UTC - device time, from TIME_SYNC */
    uint8_t utc_valid;
    /* recording */
    ohacp_dev_rec_t rec;
#if OHACP_CFG_NOISE_CONTROL
    ohacp_dev_noise_t noise;
#endif
#if OHACP_CFG_ANC_DEBUG
    ohacp_dev_debug_t debug;
#endif
#if OHACP_CFG_RECORDING_NOTICE
    ohacp_dev_notice_t notice;
#endif
#if OHACP_CFG_SETTINGS
    ohacp_device_state_t state;
    uint8_t state_known;
    uint8_t reset_due;         /* DEVICE_ACTION FACTORY_RESET was accepted */
#endif
#if OHACP_CFG_TWS
    ohacp_dev_tws_t tws;
#endif
} ohacp_dev_t;

/* Initialises the core and loads bindings. Returns OHACP_OK. */
int ohacp_dev_init(ohacp_dev_t *d, const ohacp_dev_cfg_t *cfg, const ohacp_dev_port_t *port);

/* Info characteristic value (16 bytes). */
void ohacp_dev_info(const ohacp_dev_t *d, uint8_t out[OHACP_INFO_LEN]);

/* BLE link events. att_mtu is the negotiated ATT MTU (>= 23). */
void ohacp_dev_connected(ohacp_dev_t *d, uint16_t att_mtu);
void ohacp_dev_mtu_changed(ohacp_dev_t *d, uint16_t att_mtu);
void ohacp_dev_disconnected(ohacp_dev_t *d);

/* One value written to the RX characteristic (one link packet). */
void ohacp_dev_on_rx(ohacp_dev_t *d, const uint8_t *pkt, size_t len);

/*
 * Next link packet to notify on TX; returns its length (<= ATT_MTU - 3), or 0 if nothing is
 * pending or out_cap is too small. Control messages go first (spec 2.6).
 */
size_t ohacp_dev_tx_next(ohacp_dev_t *d, uint8_t *out, size_t out_cap);

/* Timers: binding timeout, authentication lockout. */
void ohacp_dev_poll(ohacp_dev_t *d);

/* The wearer accepted (1) or rejected (0) the pending binding. */
void ohacp_dev_bind_confirm(ohacp_dev_t *d, int accept);

/* Call state from the Bluetooth stack (GET_STATUS, CALL_STATE event to all clients). */
void ohacp_dev_set_call_state(ohacp_dev_t *d, uint8_t state, uint8_t route, uint8_t sco_codec);

/* ---- Device settings and state (spec 3.11, 3.12; OHACP_CFG_SETTINGS) ---- */

/* A setting was changed on the device itself, for example with a button. */
void ohacp_dev_setting_changed(ohacp_dev_t *d, uint8_t id);
/* Battery, charging, worn, in the case: call at boot and when something changes (a level: every few
 * percent). The primary earbud reports for both. */
void ohacp_dev_set_state(ohacp_dev_t *d, const ohacp_device_state_t *state);

/*
 * The time in UTC milliseconds, for devices that learn it without a client (a clock chip, the phone's
 * Current Time Service). Clients set it with TIME_SYNC; recordings made before get their date then.
 */
void ohacp_dev_set_utc(ohacp_dev_t *d, uint64_t utc_ms);

/*
 * Number of the other party of the active call (OHACP_CFG_CALL_NUMBER, spec 5.12), as soon as the
 * platform has it, before or after the call starts: HFP +CLIP for incoming calls, the number AT+CLCC
 * gives for outgoing ones. direction OHACP_CALLDIR_*; number in ASCII, blanks and ().-/ are skipped.
 * Anything else (a name, a withheld number) is ignored. Not for a second, waiting call. Forgotten
 * when the call state goes back to idle. Never write it to a log.
 */
void ohacp_dev_set_call_number(ohacp_dev_t *d, uint8_t direction, const char *number, size_t len);

/* Erases every binding (factory reset, spec 6.3). Ends all sessions. Returns 0, or -1
 * if the storage still holds a key (it would work again after a reboot): repeat the call, or
 * erase the binding storage. */
int ohacp_dev_factory_reset(ohacp_dev_t *d);

/* ---- Capture (audio task) ---- */

#define OHACP_CAPTURE_OFF    0u  /* nothing needed for this source now */
#define OHACP_CAPTURE_PCM    1u  /* mono S16 PCM at rate_hz */
#define OHACP_CAPTURE_FRAMES 2u  /* encoded frames of codec: call frames or vendor encoder */

typedef struct {
    uint8_t mode;
    uint8_t codec;      /* OHACP_CODEC_* of the track */
    uint32_t rate_hz;
    uint16_t spf;       /* samples per frame */
} ohacp_capture_need_t;

/* What to capture for a source (OHACP_SOURCE_*). Mixing and resampling are the platform's job. */
void ohacp_dev_capture_need(ohacp_dev_t *d, uint8_t source, ohacp_capture_need_t *out);
/* PCM block; t_us is the device time of pcm[0], or OHACP_TIME_UNKNOWN. */
void ohacp_dev_capture_pcm(ohacp_dev_t *d, uint8_t source, const int16_t *pcm, size_t n,
                           uint64_t t_us);
/* One encoded frame; frame == NULL reports a frame lost on the call link (SOURCE_LOSS). */
void ohacp_dev_capture_frame(ohacp_dev_t *d, uint8_t source, const uint8_t *frame, size_t len,
                             uint64_t t_us);

/* ---- Noise control (spec 3.10; OHACP_CFG_NOISE_CONTROL) ---- */

/* The wearer changed the listening mode on the earphone (button, gesture): main / BLE task. */
void ohacp_dev_noise_local(ohacp_dev_t *d, uint8_t listen, uint8_t level);
/* The chip's ANC protection switched ANC or transparency off (instability, microphone fault). */
void ohacp_dev_anc_stopped(ohacp_dev_t *d);
/*
 * Call uplink, in place (audio task), after the chip's echo cancellation and noise reduction and
 * before the call encoder and the uplink capture tap: uplink noise reduction (OHACP_CFG_NR_UPLINK;
 * adds ohacp_nr_latency() of delay while it runs in this call) and the call recording notice
 * (OHACP_CFG_RECORDING_NOTICE). rate_hz 8000 or 16000; anything else passes unchanged.
 */
void ohacp_dev_uplink_process(ohacp_dev_t *d, int16_t *pcm, size_t n, uint32_t rate_hz);
/* What the wearer hears of the call, in place (audio task), before the speaker: the call recording
 * notice for the wearer (NOTICE_CAP LOCAL). rate_hz 8000 or 16000; anything else passes unchanged. */
void ohacp_dev_downlink_process(ohacp_dev_t *d, int16_t *pcm, size_t n, uint32_t rate_hz);
/* The uplink processing missed its deadline: noise reduction stops for good (until switched on
 * again) and the clients are told (UPLINK_NR_STOPPED). Audio task. */
void ohacp_dev_uplink_overrun(ohacp_dev_t *d);
/* One sample of the low-latency path (OHACP_CFG_ANC_ENGINE): outer and inner microphone and the
 * music sent to the speaker; returns the anti-noise to add to the speaker signal (0 when off).
 * Development firmware with OHACP_CFG_ANC_DEBUG: call it for every sample also while the listening
 * mode is off, and play no music then: during a measurement it returns the sweep (spec 3.13). */
int16_t ohacp_dev_anc_process(ohacp_dev_t *d, int16_t ref, int16_t err, int16_t music);

#if OHACP_CFG_TWS
/* ---- Two earbuds (ohacp_dev_tws.h) ---- */

/* The link to the other earbud came up (1) or is gone (0). */
void ohacp_dev_tws_link(ohacp_dev_t *d, int up);
/* One message of port.tws_send on the other earbud. */
void ohacp_dev_tws_receive(ohacp_dev_t *d, const uint8_t *msg, size_t len);
/* This earbud is now OHACP_TWS_PRIMARY or OHACP_TWS_SECONDARY. To secondary: its recording ends
 * here at once and its sessions are gone; drop the BLE link to the phone. To primary: a recording
 * goes on as soon as call audio is here (ohacp_dev_set_call_state, before or after this). */
void ohacp_dev_tws_role(ohacp_dev_t *d, uint8_t role);
/* Before a planned switch, on the primary: 1 when everything captured so far is with the phone, or
 * after 300 ms; otherwise call it again a few ms later (sending goes on meanwhile). Not needed for a
 * correct recording, only for a shorter gap. */
int ohacp_dev_tws_prepare(ohacp_dev_t *d);
#endif

#endif /* OHACP_DEV_H */
