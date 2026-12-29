/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Minimal firmware image for the linked code-size report: calls every public device API so the
 * linker keeps what an integration needs and drops the rest (--gc-sections). Built twice, with
 * and without OHACP_SIZE_USE_DEV, the difference is the OHACP share of the image.
 */
#include <stddef.h>
#include <stdint.h>

#ifdef OHACP_SIZE_USE_DEV
#include "ohacp/ohacp_dev.h"

ohacp_dev_t ohacp_size_dev; /* .bss: the device state */
static ohacp_caps_t caps;

static uint32_t now_ms(void *u) { (void)u; return 0; }
static void rnd(void *u, uint8_t *o, size_t n) { (void)u; while (n-- > 0u) { *o++ = 0; } }
static int load(void *u, uint8_t s, uint8_t r[OHACP_BINDING_REC_LEN]) { (void)u; (void)s; (void)r; return 1; }
static int store(void *u, uint8_t s, const uint8_t *r) { (void)u; (void)s; (void)r; return 0; }
static void prompt(void *u, int a) { (void)u; (void)a; }
static int tws_send(void *u, const uint8_t *m, uint16_t n) { (void)u; (void)m; (void)n; return 0; }
#endif

#if defined(OHACP_SIZE_USE_DEV) && defined(OHACP_AES_EXTERNAL)
#include "ohacp/ohacp_crypto.h"
/* Stand-in for the chip's AES block (a driver call of a few dozen bytes on a real chip). */
volatile uint8_t ohacp_size_aes[16];
void ohacp_aes128_init(ohacp_aes128_t *ctx, const uint8_t key[16]) { (void)ctx; ohacp_size_aes[0] = key[0]; }
void ohacp_aes128_encrypt(const ohacp_aes128_t *ctx, const uint8_t in[16], uint8_t out[16])
{
    uint8_t i;
    (void)ctx;
    for (i = 0; i < 16u; i++) { out[i] = (uint8_t)(in[i] ^ ohacp_size_aes[i]); }
}
#endif

volatile uint8_t ohacp_size_in[256];
volatile size_t ohacp_size_n;

int main(void)
{
#ifdef OHACP_SIZE_USE_DEV
    static const ohacp_dev_port_t port = {now_ms, rnd, load, store, prompt, NULL, NULL, NULL,
                                          NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
                                          NULL, NULL, NULL, tws_send, NULL, NULL, NULL};
    ohacp_dev_cfg_t cfg = {{0}, 0, 0, &caps};
#if OHACP_CFG_CAPS_PAGE
    static const uint8_t page[64] = {0}; /* stands in for the generated page */
    cfg.caps_page = page;
    cfg.caps_page_len = sizeof page;
#endif
    ohacp_capture_need_t need;
    uint8_t pkt[256], info[OHACP_INFO_LEN];
    int16_t pcm[16];
    size_t n = ohacp_size_n;
    ohacp_dev_init(&ohacp_size_dev, &cfg, &port);
    ohacp_dev_connected(&ohacp_size_dev, 247);
    ohacp_dev_mtu_changed(&ohacp_size_dev, 247);
    ohacp_dev_info(&ohacp_size_dev, info);
    ohacp_dev_on_rx(&ohacp_size_dev, (const uint8_t *)ohacp_size_in, n);
    n += ohacp_dev_tx_next(&ohacp_size_dev, pkt, sizeof pkt);
    ohacp_dev_poll(&ohacp_size_dev);
    ohacp_dev_bind_confirm(&ohacp_size_dev, 1);
    ohacp_dev_set_call_state(&ohacp_size_dev, 3, 1, 2);
    ohacp_dev_capture_need(&ohacp_size_dev, 1, &need);
#ifndef OHACP_SIZE_PASSTHROUGH /* earphones that only forward the call codec's frames */
    ohacp_dev_capture_pcm(&ohacp_size_dev, 1, pcm, sizeof pcm / sizeof pcm[0], 0);
#endif
    ohacp_dev_capture_frame(&ohacp_size_dev, 2, pkt, 57, 0);
    ohacp_dev_uplink_process(&ohacp_size_dev, pcm, sizeof pcm / sizeof pcm[0], 16000);
    ohacp_dev_uplink_overrun(&ohacp_size_dev);
    ohacp_dev_downlink_process(&ohacp_size_dev, pcm, sizeof pcm / sizeof pcm[0], 16000);
    ohacp_dev_noise_local(&ohacp_size_dev, 1, 0);
    ohacp_dev_anc_stopped(&ohacp_size_dev);
    n += (size_t)ohacp_dev_anc_process(&ohacp_size_dev, pcm[0], pcm[1], pcm[2]);
    ohacp_dev_factory_reset(&ohacp_size_dev);
#if OHACP_CFG_TWS
    ohacp_dev_tws_link(&ohacp_size_dev, 1);
    ohacp_dev_tws_receive(&ohacp_size_dev, pkt, n);
    n += (size_t)ohacp_dev_tws_prepare(&ohacp_size_dev);
    ohacp_dev_tws_role(&ohacp_size_dev, info[1]);
#endif
    ohacp_dev_disconnected(&ohacp_size_dev);
    return (int)(n + info[0] + need.mode);
#else
    return (int)ohacp_size_n + ohacp_size_in[0];
#endif
}
