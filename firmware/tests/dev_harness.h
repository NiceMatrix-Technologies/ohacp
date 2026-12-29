/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Test harness: one device core on a fake platform, and a fake BLE link in both directions. */
#ifndef DEV_HARNESS_H
#define DEV_HARNESS_H

#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_dev.h"

#define HX_MSG_MAX 1100u
#define HX_MSGS    32u

typedef struct {
    uint8_t data[HX_MSG_MAX];
    size_t len;
} hx_msg_t;

extern ohacp_dev_t hx_dev;
extern ohacp_caps_t hx_caps;
extern uint32_t hx_now;
extern int hx_prompt;           /* last bind_prompt state */
extern int hx_store_fail;       /* make binding_store fail (1: always, 2: only erasing) */
extern unsigned hx_store_writes;
extern int hx_lock_depth;     /* lock nesting (must stay 0 or 1) */
extern uint16_t hx_spool_bytes; /* retention store limit for the next hx_reset (0: all) */
extern uint32_t hx_features;    /* features at init (0: call features only) */
/* Simulated NOR flash for ARCHIVE (erased by hx_reset, kept by hx_reboot). hx_flash_sectors:
 * sectors handed to the core at the next init (0: no flash callbacks). */
#define HX_FLASH_SECTORS 64u
#define HX_FLASH_SECTOR  4096u
#define HX_FLASH_UNIT    4u
extern uint8_t hx_flash[HX_FLASH_SECTORS * HX_FLASH_SECTOR];
extern uint16_t hx_flash_sectors;
extern unsigned hx_flash_erases, hx_flash_progs;
extern int hx_flash_fail;       /* make flash_prog fail */
/* Settings store (capture policy), cleared by hx_reset; hx_store_fail also fails it. */
extern uint8_t hx_setting[64];
extern int hx_setting_len;
extern unsigned hx_setting_writes;
extern uint8_t hx_noise_setting[8];
extern int hx_noise_setting_len;
extern uint8_t hx_id_setting[8];    /* recording identifiers */
extern int hx_id_setting_len;
extern unsigned hx_id_writes;       /* attempts, failed ones too */
/* port.noise_apply: calls, last values, make it fail. */
extern unsigned hx_noise_applies;
extern uint8_t hx_noise_listen, hx_noise_level;
extern int hx_noise_fail;
extern int hx_no_noise_hook;    /* next init without port.noise_apply */
/* Call recording notice: settings, audio storage (port.notice_read / write when hx_notice_port at
 * init), a built-in clip for the next init. */
#define HX_NOTICE_FLASH 40000u
extern uint8_t hx_notice_setting[64];
extern int hx_notice_setting_len;
extern uint8_t hx_notice_flash[HX_NOTICE_FLASH];
extern int hx_notice_port;
extern int hx_notice_read_fail;
extern unsigned hx_notice_writes, hx_notice_reads;
extern const uint8_t *hx_notice_builtin;
extern uint32_t hx_notice_builtin_len;
#if OHACP_CFG_NOISE_CONTROL && OHACP_CFG_ANC_ENGINE
extern const ohacp_anc_params_t *hx_anc_params; /* OpenANC parameters for the next init */
extern uint8_t hx_anc_count;
extern const uint8_t hx_design_key[16]; /* OHACP_CFG_ANC_DEBUG */
#endif

/* Fresh platform state (empty binding store) and a device initialised on it. */
void hx_reset(void);
/* Re-initialises the device on the existing store (simulated reboot). */
void hx_reboot(void);
void hx_connect(uint16_t att_mtu);
/* Writes a message to RX as link packets of at most ATT_MTU - 3 bytes with the given TAG. */
void hx_send(const uint8_t *msg, size_t len, uint8_t tag);
/* Pulls every pending TX packet and reassembles them; returns the number of messages. */
size_t hx_recv(hx_msg_t *out, size_t max);

#endif /* DEV_HARNESS_H */
