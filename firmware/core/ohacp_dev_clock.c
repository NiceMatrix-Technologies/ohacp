/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Date and time (spec 5.9): an earphone has no clock of its own, it learns the time from a client
 * (TIME_SYNC), the other earbud or the platform. Recordings made before that keep the time since
 * the device started, and get their date as soon as the time is known; only a restart in between
 * leaves it unknown (0). start_local: start_utc_s holds seconds of device time.
 */
#include "ohacp_dev_priv.h"

static uint32_t seconds(int64_t us)
{
    return us > 0 ? (uint32_t)((uint64_t)us / 1000000u) : 0u;
}

void ohacp_dev_clock_stamp(ohacp_dev_t *d, ohacp_dev_srec_t *e)
{
    int64_t now = (int64_t)ohacp_dev_now_us(d);
    e->start_local = (uint8_t)!d->utc_valid;
    e->start_utc_s = seconds(d->utc_valid ? now + d->utc_offset_us : now);
#if OHACP_DEV_ARCHIVE
    e->start_due = (uint8_t)(d->utc_valid && e->arc_id != 0u); /* META is on flash already */
#endif
}

uint32_t ohacp_dev_clock_start(const ohacp_dev_srec_t *e)
{
    return e->start_local ? 0u : e->start_utc_s;
}

void ohacp_dev_clock_set(ohacp_dev_t *d, uint64_t utc_us)
{
    int first = !d->utc_valid;
    uint16_t i;
    d->utc_offset_us = (int64_t)(utc_us - ohacp_dev_now_us(d));
    d->utc_valid = 1;
    if (!first) {
        return;
    }
    ohacp_dev_lock(d);
    for (i = 0; OHACP_DEV_SPOOL && i < OHACP_DEV_SREC_N; i++) {
        ohacp_dev_srec_t *e = &d->rec.srec[i];
        if (e->used && e->start_local) {
            e->start_local = 0;
            e->start_utc_s = seconds((int64_t)((uint64_t)e->start_utc_s * 1000000u) + d->utc_offset_us);
#if OHACP_DEV_ARCHIVE
            e->start_due = e->arc_id != 0u;
#endif
        }
    }
#if OHACP_DEV_ARCHIVE
    for (i = 0; i < OHACP_CFG_ARCHIVE_RECORDINGS; i++) {
        ohacp_dev_aidx_t *x = &d->rec.aidx[i];
        if (x->arc_id != 0u && (x->flags & OHACP_DEV_IDX_LOCAL) != 0u) {
            x->flags = (uint8_t)((x->flags & ~OHACP_DEV_IDX_LOCAL) | OHACP_DEV_IDX_START);
            x->start_utc_s = seconds((int64_t)((uint64_t)x->start_utc_s * 1000000u) + d->utc_offset_us);
        }
    }
#endif
    ohacp_dev_unlock(d);
}

void ohacp_dev_set_utc(ohacp_dev_t *d, uint64_t utc_ms)
{
    ohacp_dev_clock_set(d, utc_ms * 1000u);
}
