/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * M0 probe Flash test (T5): programs the region at a fixed byte rate while the call and the BLE
 * probe run, timing every erase and program call (and marking them on a GPIO).
 *   ERASE_AS_YOU_GO: a sector is erased when programming reaches it.
 *   PREERASED: the whole region is erased first, one sector per poll, before programming starts;
 *   only the first pass through the region is program-only (it wraps to erase-as-you-go), so
 *   size the region or the run accordingly (64 kbit/s needs 480 KiB per minute).
 * At most a few operations per poll, so a poll never holds the caller for long.
 */
#include <string.h>

#include "m0_probe_priv.h"

#define MAX_PAGES_PER_POLL 4u

int m0_probe_flash_start(m0_probe_t *p, uint8_t mode, uint16_t kbps)
{
    const m0_probe_port_t *f = &p->port;
    if (f->flash_erase == NULL || f->flash_prog == NULL || f->flash_sectors == 0u ||
        f->flash_page == 0u || f->flash_page > M0_PROBE_FLASH_PAGE_MAX ||
        f->flash_sector_size % f->flash_page != 0u || kbps == 0u ||
        mode > M0_PROBE_FLASH_PREERASED) {
        return -1;
    }
    p->flash_mode = mode;
    p->flash_kbps = kbps;
    p->flash_addr = 0;
    p->flash_erased_to = 0;
    p->flash_owed_bits = 0;
    p->flash_preparing = mode == M0_PROBE_FLASH_PREERASED;
    p->flash_last_us = f->now_us(f->user);
    memset(p->flash_buf, 0x5A, sizeof p->flash_buf);
    p->flash_running = 1;
    return 0;
}

static uint32_t timed_erase(m0_probe_t *p, uint32_t sector)
{
    const m0_probe_port_t *f = &p->port;
    uint64_t t0, t;
    if (f->gpio_mark != NULL) {
        f->gpio_mark(f->user, 1);
    }
    t0 = f->now_us(f->user);
    if (f->flash_erase(f->user, sector) != 0) {
        p->st.flash_errors++;
    }
    t = f->now_us(f->user) - t0;
    if (f->gpio_mark != NULL) {
        f->gpio_mark(f->user, 0);
    }
    p->st.flash_erases++;
    if (t > p->st.max_erase_us) {
        p->st.max_erase_us = (uint32_t)t;
    }
    return f->flash_sector_size;
}

static void timed_prog(m0_probe_t *p)
{
    const m0_probe_port_t *f = &p->port;
    uint64_t t0, t;
    if (f->gpio_mark != NULL) {
        f->gpio_mark(f->user, 1);
    }
    t0 = f->now_us(f->user);
    if (f->flash_prog(f->user, p->flash_addr, p->flash_buf, f->flash_page) != 0) {
        p->st.flash_errors++;
    }
    t = f->now_us(f->user) - t0;
    if (f->gpio_mark != NULL) {
        f->gpio_mark(f->user, 0);
    }
    p->st.flash_progs++;
    if (t > p->st.max_prog_us) {
        p->st.max_prog_us = (uint32_t)t;
    }
}

void m0_probe_flash_poll(m0_probe_t *p, uint64_t now)
{
    const m0_probe_port_t *f = &p->port;
    uint32_t region = f->flash_sectors * f->flash_sector_size;
    unsigned i;
    if (!p->flash_running) {
        return;
    }
    if (p->flash_preparing) { /* one sector per poll, the rate clock starts afterwards */
        p->flash_erased_to += timed_erase(p, p->flash_erased_to / f->flash_sector_size);
        p->flash_preparing = p->flash_erased_to < region;
        p->flash_last_us = now;
        return;
    }
    p->flash_owed_bits += (now - p->flash_last_us) * p->flash_kbps / 1000u;
    p->flash_last_us = now;
    for (i = 0; i < MAX_PAGES_PER_POLL && p->flash_owed_bits >= (uint64_t)f->flash_page * 8u; i++) {
        if (p->flash_addr >= region) { /* wrap: from now on erase as we go */
            p->flash_addr = 0;
            p->flash_erased_to = 0;
        }
        if (p->flash_addr == p->flash_erased_to) {
            p->flash_erased_to += timed_erase(p, p->flash_addr / f->flash_sector_size);
        }
        timed_prog(p);
        p->flash_addr += f->flash_page;
        p->flash_owed_bits -= (uint64_t)f->flash_page * 8u;
    }
    if (p->flash_owed_bits / 8u > p->st.flash_lag_max) {
        p->st.flash_lag_max = (uint32_t)(p->flash_owed_bits / 8u);
    }
}
