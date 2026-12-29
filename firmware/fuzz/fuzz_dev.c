/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Fuzz target: arbitrary link packets written to RX (spec 3.9: any byte sequence, no crash).
 * Input: [mtu selector][len][packet]... ; control bytes also drive time, polling, binding
 * confirmation and disconnection.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ohacp/ohacp_dev.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static uint32_t now;
static uint32_t rng;
static uint8_t store[OHACP_CFG_BIND_SLOTS][OHACP_BINDING_REC_LEN];
static uint8_t used[OHACP_CFG_BIND_SLOTS];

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

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static const ohacp_dev_port_t port = {now_ms, rnd, load, save, prompt, NULL, NULL, NULL,
                                          NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
                                          NULL, NULL, NULL, NULL, NULL, NULL, NULL};
    static ohacp_dev_t dev;
    static ohacp_caps_t caps;
    ohacp_dev_cfg_t cfg;
    uint8_t out[600];
    size_t pos = 1, n;

    if (size < 1u) {
        return 0;
    }
    now = 1000;
    rng = 1;
    memset(used, 0, sizeof used);
    used[0] = 1; /* one stored binding so AUTH paths run */
    memset(store[0], 0x5A, OHACP_BINDING_REC_LEN);
    store[0][0] = 1;
    store[0][1] = 1;
    ohacp_caps_init(&caps);
    memset(&cfg, 0, sizeof cfg);
    cfg.caps = &caps;
    ohacp_dev_init(&dev, &cfg, &port);
    ohacp_dev_connected(&dev, (uint16_t)(23u + data[0]));

    while (pos < size) {
        uint8_t len = data[pos++];
        if (len >= 0xF0u) { /* control: time, poll, confirm, reconnect */
            now += (uint32_t)(len & 0x0Fu) * 4000u;
            ohacp_dev_poll(&dev);
            if (len == 0xFEu) ohacp_dev_bind_confirm(&dev, 1);
            if (len == 0xFFu) ohacp_dev_connected(&dev, 23);
            continue;
        }
        n = size - pos < len ? size - pos : len;
        ohacp_dev_on_rx(&dev, data + pos, n);
        pos += n;
        while (ohacp_dev_tx_next(&dev, out, sizeof out) > 0u) {
        }
    }
    ohacp_dev_disconnected(&dev);
    return 0;
}
