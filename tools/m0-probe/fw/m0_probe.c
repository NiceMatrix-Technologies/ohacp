/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* M0 probe: control commands, the DATA sender and the STAT value. Flash test: m0_probe_flash.c. */
#include "m0_probe.h"

#include <string.h>

#include "m0_probe_priv.h"

#define MAX_SENDS_PER_POLL 32u
#define MAX_OWED_BITS      (64ull * 1000u * 1000u) /* fixed rate: credit capped at 64 Mbit */

static void put32(uint8_t *b, uint32_t v)
{
    b[0] = (uint8_t)v;
    b[1] = (uint8_t)(v >> 8);
    b[2] = (uint8_t)(v >> 16);
    b[3] = (uint8_t)(v >> 24);
}

static uint16_t get16(const uint8_t *b)
{
    return (uint16_t)(b[0] | (b[1] << 8));
}

void m0_probe_init(m0_probe_t *p, const m0_probe_port_t *port)
{
    memset(p, 0, sizeof *p);
    p->port = *port;
    p->att_mtu = 23;
}

void m0_probe_connected(m0_probe_t *p, uint16_t att_mtu)
{
    p->connected = 1;
    p->att_mtu = att_mtu < 23u ? 23u : att_mtu;
}

void m0_probe_mtu_changed(m0_probe_t *p, uint16_t att_mtu)
{
    p->att_mtu = att_mtu < 23u ? 23u : att_mtu;
}

void m0_probe_disconnected(m0_probe_t *p)
{
    p->connected = 0;
    p->running = 0; /* the phone starts a new run after reconnecting */
    p->blocked = 0;
}

static uint16_t packet_size(const m0_probe_t *p)
{
    uint16_t max = (uint16_t)(p->att_mtu - 3u), n = p->payload == 0u ? max : p->payload;
    if (n > max) {
        n = max;
    }
    if (n > M0_PROBE_PKT_MAX) {
        n = M0_PROBE_PKT_MAX;
    }
    return n < M0_PROBE_HDR ? (uint16_t)M0_PROBE_HDR : n;
}

int m0_probe_ctrl(m0_probe_t *p, const uint8_t *data, size_t len)
{
    if (len < 1u) {
        return -1;
    }
    switch (data[0]) {
    case M0_PROBE_OP_START:
        if (len < 8u || data[1] > M0_PROBE_MODE_FIXED_RATE ||
            (data[1] == M0_PROBE_MODE_FIXED_RATE && get16(data + 2) == 0u)) {
            return -1;
        }
        p->mode = data[1];
        p->rate_kbps = get16(data + 2);
        p->payload = get16(data + 4);
        p->seconds = get16(data + 6);
        p->start_us = p->last_us = p->port.now_us(p->port.user);
        p->owed_bits = 0;
        p->blocked = 0;
        p->running = 1;
        return 0;
    case M0_PROBE_OP_STOP:
        p->running = 0;
        return 0;
    case M0_PROBE_OP_RESET_STATS:
        memset(&p->st, 0, sizeof p->st);
        return 0;
    case M0_PROBE_OP_FLASH_START:
        return len < 4u ? -1 : m0_probe_flash_start(p, data[1], get16(data + 2));
    case M0_PROBE_OP_FLASH_STOP:
        p->flash_running = 0;
        return 0;
    default:
        return -1;
    }
}

static void send_due(m0_probe_t *p, uint64_t now)
{
    uint16_t n = packet_size(p);
    unsigned i;
    if (p->mode == M0_PROBE_MODE_FIXED_RATE) {
        p->owed_bits += (now - p->last_us) * p->rate_kbps / 1000u;
        if (p->owed_bits > MAX_OWED_BITS) {
            p->owed_bits = MAX_OWED_BITS;
        }
    }
    p->last_us = now;
    for (i = 0; i < MAX_SENDS_PER_POLL; i++) {
        if (p->mode == M0_PROBE_MODE_FIXED_RATE && p->owed_bits < (uint64_t)n * 8u) {
            break;
        }
        put32(p->pkt, p->seq);
        put32(p->pkt + 4, (uint32_t)now);
        put32(p->pkt + 8, (uint32_t)(p->owed_bits / 8u));
        if (p->port.notify(p->port.user, p->pkt, n) != 0) {
            p->st.rejects++;
            if (!p->blocked) {
                p->blocked = 1;
                p->blocked_since_us = now;
            }
            break;
        }
        if (p->blocked) {
            uint64_t w = now - p->blocked_since_us;
            p->st.max_block_us = w > p->st.max_block_us ? (uint32_t)w : p->st.max_block_us;
            p->blocked = 0;
        }
        p->seq++;
        p->st.packets++;
        p->st.bytes += n;
        if (p->mode == M0_PROBE_MODE_FIXED_RATE) {
            p->owed_bits -= (uint64_t)n * 8u;
        }
    }
    p->st.backlog = (uint32_t)(p->owed_bits / 8u);
    if (p->st.backlog > p->st.max_backlog) {
        p->st.max_backlog = p->st.backlog;
    }
}

void m0_probe_poll(m0_probe_t *p)
{
    uint64_t now = p->port.now_us(p->port.user);
    if (p->running && p->seconds != 0u && now - p->start_us >= (uint64_t)p->seconds * 1000000u) {
        p->running = 0;
    }
    if (p->running && p->connected) {
        send_due(p, now);
    }
    m0_probe_flash_poll(p, now);
}

void m0_probe_stats(const m0_probe_t *p, uint8_t out[M0_PROBE_STAT_LEN])
{
    const uint32_t v[M0_PROBE_STAT_LEN / 4u] = {
        p->st.packets, p->st.bytes, p->st.rejects, p->st.max_block_us,
        p->st.max_backlog, p->st.backlog, p->st.flash_erases, p->st.flash_progs,
        p->st.flash_errors, p->st.max_erase_us, p->st.max_prog_us, p->st.flash_lag_max,
    };
    unsigned i;
    for (i = 0; i < M0_PROBE_STAT_LEN / 4u; i++) {
        put32(out + 4u * i, v[i]);
    }
}
