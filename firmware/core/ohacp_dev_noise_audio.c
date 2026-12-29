/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Noise control on the audio paths (spec 3.10, ADR-0013), called from the audio task or the
 * low-latency path; only flags go back to ohacp_dev_noise.c (events from ohacp_dev_poll).
 *
 * Uplink noise reduction (OHACP_CFG_NR_UPLINK; the call must never get worse): off = not
 * processed at all (no delay); switching on takes effect at the next call so the delay never
 * changes during a call; switching off fades to bypass at once; a missed deadline stops it for
 * good (UPLINK_NR_STOPPED) until switched on again.
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"

#if OHACP_CFG_NOISE_CONTROL

#if OHACP_DEV_ANC_ENGINE
/* The parameters of the setting: level 1 first, 0 = the first (default) level. */
static const ohacp_anc_params_t *pick(const ohacp_dev_t *d)
{
    const ohacp_noise_state_t *s = &d->noise.st;
    uint8_t i = s->level > 0u ? (uint8_t)(s->level - 1u) : 0u;
#if OHACP_CFG_ANC_DEBUG
    const ohacp_anc_params_t *loaded = ohacp_dev_anc_loaded(d, s->listen, s->level);
    if (loaded != NULL) {
        return loaded;
    }
#endif
    if (s->listen == OHACP_LISTEN_ANC && d->cfg.anc_count > 0u) {
        return &d->cfg.anc_params[i < d->cfg.anc_count ? i : d->cfg.anc_count - 1u];
    }
    if (s->listen == OHACP_LISTEN_TRANSPARENCY && d->cfg.transparency_count > 0u) {
        return &d->cfg.transparency_params[i < d->cfg.transparency_count ? i : d->cfg.transparency_count - 1u];
    }
    return NULL;
}

void ohacp_dev_anc_init(ohacp_dev_t *d)
{
    ohacp_anc_init(&d->noise.anc, d->cfg.anc_rate_hz != 0u ? d->cfg.anc_rate_hz : 48000u);
    d->noise.anc_stop_seen = 0u;
}

void ohacp_dev_anc_apply(ohacp_dev_t *d)
{
    ohacp_anc_select(&d->noise.anc, pick(d)); /* clears a protection stop: tries again */
    d->noise.anc_stop_seen = 0u;
}

/* BLE task (poll): report a protection stop of the engine once. */
void ohacp_dev_anc_check(ohacp_dev_t *d)
{
    if (!d->noise.anc_stop_seen &&
        (ohacp_anc_status(&d->noise.anc) & (OHACP_ANC_ST_UNSTABLE | OHACP_ANC_ST_MIC)) != 0u) {
        d->noise.anc_stop_seen = 1u;
        d->noise.st.flags |= OHACP_NOISEFLAG_ANC_STOPPED;
        d->noise.pending = 1u;
    }
}

int16_t ohacp_dev_anc_process(ohacp_dev_t *d, int16_t ref, int16_t err, int16_t music)
{
#if OHACP_DEV_ANC_MEASURE
    if (d->debug.run) {
        return ohacp_dev_measure_sample(d, ref, err, music);
    }
#endif
    return ohacp_anc_process(&d->noise.anc, ref, err, music);
}
#else
int16_t ohacp_dev_anc_process(ohacp_dev_t *d, int16_t ref, int16_t err, int16_t music)
{
    (void)d;
    (void)ref;
    (void)err;
    (void)music;
    return 0;
}
#endif

void ohacp_dev_noise_call(ohacp_dev_t *d, uint8_t state)
{
#if OHACP_DEV_NR_UPLINK
    if (state == OHACP_CALL_IDLE) {
        d->noise.call_ended = 1u;
    }
#else
    (void)d;
    (void)state;
#endif
}

void ohacp_dev_nr_uplink(ohacp_dev_t *d, int16_t *pcm, size_t n, uint32_t rate_hz)
{
#if OHACP_DEV_NR_UPLINK
    uint8_t run;
    if (d->noise.call_ended) { /* a new call: decide again from the setting */
        d->noise.call_ended = 0u;
        d->noise.nr_rate = 0u;
        d->noise.in_call = 0u;
    }
    ohacp_dev_lock(d);
    if (!d->noise.in_call && d->noise.st.uplink_nr &&
        (d->noise.st.flags & OHACP_NOISEFLAG_UPLINK_NR_STOPPED) == 0u &&
        ohacp_nr_init(&d->noise.nr, rate_hz, 0) == 0) {
        d->noise.nr_rate = rate_hz; /* starts with the call (bypassed while it settles) */
    }
    d->noise.in_call = 1u; /* switched on later in this call: it starts with the next call */
    run = d->noise.nr_rate != 0u && d->noise.nr_rate == rate_hz;
    ohacp_dev_unlock(d);
    if (run) {
        ohacp_nr_process(&d->noise.nr, pcm, pcm, n);
    }
#else
    (void)d;
    (void)pcm;
    (void)n;
    (void)rate_hz;
#endif
}

void ohacp_dev_nr_overrun(ohacp_dev_t *d)
{
#if OHACP_DEV_NR_UPLINK
    ohacp_dev_lock(d);
    if (d->noise.nr_rate != 0u) {
        ohacp_nr_overrun(&d->noise.nr);
        d->noise.st.flags |= OHACP_NOISEFLAG_UPLINK_NR_STOPPED;
        d->noise.pending = 1u;
    }
    ohacp_dev_unlock(d);
#else
    (void)d;
#endif
}

#else /* !OHACP_CFG_NOISE_CONTROL: the public entry points do nothing */

void ohacp_dev_noise_local(ohacp_dev_t *d, uint8_t listen, uint8_t level)
{
    (void)d;
    (void)listen;
    (void)level;
}

void ohacp_dev_anc_stopped(ohacp_dev_t *d)
{
    (void)d;
}

int16_t ohacp_dev_anc_process(ohacp_dev_t *d, int16_t ref, int16_t err, int16_t music)
{
    (void)d;
    (void)ref;
    (void)err;
    (void)music;
    return 0;
}

#endif
