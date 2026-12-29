/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Test-only wrapper of the emulator core for the App SDK tests (see include/ohacp_emu.h). */
#define _DEFAULT_SOURCE /* arc4random_buf with glibc in C99 mode */
#include "ohacp_emu.h"

#include <stdlib.h>

#include "periph_pair.h"

struct ohacp_emu {
    uint8_t paired;
    union {
        periph_t p;
        periph_pair_t pair;
    } u;
};

static periph_t *ear(ohacp_emu_t *e)
{
    return e->paired ? periph_pair_primary(&e->u.pair) : &e->u.p;
}

static uint32_t clock_of(const ohacp_emu_t *e, uint32_t now_ms)
{
    return e->paired ? periph_pair_clock(&e->u.pair, now_ms) : now_ms;
}

static void emu_random(void *user, uint8_t *out, size_t n)
{
    (void)user;
    arc4random_buf(out, n);
}

static ohacp_emu_t *create(uint8_t paired, uint16_t spool_bytes, uint32_t flash_kib, uint32_t now_ms)
{
    periph_cfg_t cfg = {NULL, 0, 0, emu_random, NULL, NULL, NULL, 0, NULL, 0, NULL};
    ohacp_emu_t *e = calloc(1, sizeof *e);
    cfg.spool_bytes = spool_bytes;
    cfg.flash_kib = flash_kib;
    if (e != NULL) {
        e->paired = paired;
        if ((paired ? periph_pair_init(&e->u.pair, &cfg, now_ms) : periph_init(&e->u.p, &cfg, now_ms)) != 0) {
            free(e);
            e = NULL;
        }
    }
    return e;
}

ohacp_emu_t *ohacp_emu_create_flash(uint16_t spool_bytes, uint32_t flash_kib, uint32_t now_ms)
{
    return create(0, spool_bytes, flash_kib, now_ms);
}

ohacp_emu_t *ohacp_emu_create(uint16_t spool_bytes, uint32_t now_ms)
{
    return create(0, spool_bytes, 0, now_ms);
}

ohacp_emu_t *ohacp_emu_create_pair(uint16_t spool_bytes, uint32_t flash_kib, uint32_t now_ms)
{
    return create(1, spool_bytes, flash_kib, now_ms);
}

int ohacp_emu_dropped(ohacp_emu_t *e)
{
    int dropped = e->paired && e->u.pair.dropped;
    if (dropped) {
        e->u.pair.dropped = 0;
    }
    return dropped;
}

void ohacp_emu_destroy(ohacp_emu_t *e)
{
    if (e != NULL && e->paired) {
        periph_pair_close(&e->u.pair);
    } else if (e != NULL) {
        periph_close(&e->u.p);
    }
    free(e);
}

size_t ohacp_emu_info(const ohacp_emu_t *e, uint8_t *out, size_t cap)
{
    if (cap < OHACP_INFO_LEN) {
        return 0;
    }
    periph_info(e->paired ? &e->u.pair.ear[e->u.pair.primary] : &e->u.p, out);
    return OHACP_INFO_LEN;
}

void ohacp_emu_link_up(ohacp_emu_t *e, uint16_t att_mtu, uint32_t now_ms)
{
    periph_link_up(ear(e), att_mtu, clock_of(e, now_ms));
}

void ohacp_emu_link_down(ohacp_emu_t *e, uint32_t now_ms)
{
    periph_link_down(ear(e), clock_of(e, now_ms));
}

void ohacp_emu_rx(ohacp_emu_t *e, const uint8_t *pkt, size_t len, uint32_t now_ms)
{
    periph_rx(ear(e), pkt, len, clock_of(e, now_ms));
}

size_t ohacp_emu_tx_next(ohacp_emu_t *e, uint8_t *out, size_t cap, uint32_t now_ms)
{
    return periph_tx_next(ear(e), out, cap, clock_of(e, now_ms));
}

void ohacp_emu_tick(ohacp_emu_t *e, uint32_t now_ms)
{
    if (e->paired) {
        periph_pair_tick(&e->u.pair, now_ms);
    } else {
        periph_tick(&e->u.p, now_ms);
    }
}

void ohacp_emu_command(ohacp_emu_t *e, const char *line, uint32_t now_ms)
{
    if (e->paired) {
        (void)periph_pair_command(&e->u.pair, line, now_ms);
    } else {
        (void)periph_command(&e->u.p, line, now_ms);
    }
}

uint32_t ohacp_emu_captured(const ohacp_emu_t *e, uint8_t track)
{
    const periph_t *p = e->paired ? &e->u.pair.ear[e->u.pair.primary] : &e->u.p;
    return track < OHACP_DEV_TRACKS ? p->dev.rec.tracks[track].cap_seq : 0u;
}
