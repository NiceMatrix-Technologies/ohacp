/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * The platform's in-place call audio hooks (audio task): uplink noise reduction first, then the
 * call recording notice, so the notice is never treated as noise and is what the other party and
 * the uplink capture get.
 */
#include "ohacp_dev_priv.h"

void ohacp_dev_uplink_process(ohacp_dev_t *d, int16_t *pcm, size_t n, uint32_t rate_hz)
{
    ohacp_dev_nr_uplink(d, pcm, n, rate_hz);
    ohacp_dev_notice_uplink(d, pcm, n, rate_hz);
    (void)d, (void)pcm, (void)n, (void)rate_hz;
}

void ohacp_dev_downlink_process(ohacp_dev_t *d, int16_t *pcm, size_t n, uint32_t rate_hz)
{
    ohacp_dev_notice_downlink(d, pcm, n, rate_hz);
    (void)d, (void)pcm, (void)n, (void)rate_hz;
}

void ohacp_dev_uplink_overrun(ohacp_dev_t *d)
{
    ohacp_dev_nr_overrun(d);
    (void)d;
}
