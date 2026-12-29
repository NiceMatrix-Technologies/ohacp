/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Call recording notice on the audio paths (spec 5.11, ADR-0015), audio task. The notice is
 * decoded sample by sample from the prefetched frames (no PCM buffer), interpolated to 16 kHz for
 * wideband calls and added to the call audio while that audio is lowered by 6 dB (10 ms ramps).
 * Never waits: when the prefetched audio runs dry the notice stops and is reported INCOMPLETE.
 *
 * The leading path (uplink when the device has UPLINK, else downlink) reads the ring directly; the
 * producer never overwrites a frame it has not finished. The other path copies each frame under
 * the lock and simply skips frames it has fallen behind on.
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

#if OHACP_CFG_RECORDING_NOTICE

#define RING      ((uint32_t)OHACP_CFG_NOTICE_FRAMES)
#define DUCK_FULL 32767
#define DUCK_HALF 16384               /* -6 dB */
#define DUCK_STEP 205                 /* about 10 ms from full to half at 8 kHz */
#define NEXT_OK   0
#define NEXT_END  1
#define NEXT_DRY  2

static int16_t sat16(int32_t v)
{
    return (int16_t)(v > 32767 ? 32767 : (v < -32768 ? -32768 : v));
}

/* Next 8 kHz notice sample of a path. */
static int next8(ohacp_dev_t *d, ohacp_dev_notice_cursor_t *c, int lead, int16_t *out)
{
    ohacp_dev_notice_t *n = &d->notice;
    const uint8_t *f;
    if (c->k == 0u) {
        if (c->frame >= n->frames) {
            return NEXT_END;
        }
        if (!lead) {
            ohacp_dev_lock(d);
            if (n->produced > RING && c->frame < n->produced - RING) {
                c->frame = n->produced - RING; /* fell behind: skip ahead */
            }
            if (c->frame >= n->produced) {
                ohacp_dev_unlock(d);
                return NEXT_DRY;
            }
            memcpy(c->own, n->ring[c->frame % RING], sizeof c->own);
            ohacp_dev_unlock(d);
        } else if (c->frame >= n->produced) {
            return NEXT_DRY;
        }
        if (ohacp_adpcm_frame_load(&c->st, lead ? n->ring[c->frame % RING] : c->own) != OHACP_OK) {
            return NEXT_DRY;
        }
    }
    f = lead ? n->ring[c->frame % RING] : c->own;
    *out = ohacp_adpcm_get_sample(&c->st, f, c->k);
    if (++c->k == OHACP_NOTICE_FRAME_SPF) {
        c->k = 0u;
        c->frame++;
    }
    return NEXT_OK;
}

static void finish(ohacp_dev_t *d, uint8_t result)
{
    ohacp_dev_notice_t *n = &d->notice;
    ohacp_dev_lock(d);
    if (n->phase == OHACP_DEV_NOTICE_PLAYING) {
        n->phase = OHACP_DEV_NOTICE_DONE;
        n->result = result;
        n->report = 1u; /* NOTICE_STATE goes out from ohacp_dev_poll */
    }
    ohacp_dev_unlock(d);
}

/* Mixes the notice into one block of a path; returns NEXT_END / NEXT_DRY when the notice stopped. */
static int mix(ohacp_dev_t *d, ohacp_dev_notice_cursor_t *c, int lead, int16_t *pcm, size_t len, int wide)
{
    int st = NEXT_OK;
    size_t i;
    for (i = 0; i < len; i++) {
        int32_t v = 0;
        int playing = st == NEXT_OK && d->notice.phase == OHACP_DEV_NOTICE_PLAYING;
        if (playing) {
            if (!wide || !c->half) {
                int16_t s;
                st = next8(d, c, lead, &s);
                if (st == NEXT_OK) {
                    c->prev = c->cur;
                    c->cur = s;
                }
                playing = st == NEXT_OK;
            }
            if (playing) {
                v = (wide && !c->half) ? ((int32_t)c->prev + c->cur) / 2 : c->cur;
                c->half = (uint8_t)(wide && !c->half);
            }
        }
        if (playing && c->duck > DUCK_HALF) {
            c->duck = (uint16_t)(c->duck - DUCK_STEP < DUCK_HALF ? DUCK_HALF : c->duck - DUCK_STEP);
        } else if (!playing && c->duck < DUCK_FULL) {
            c->duck = (uint16_t)(c->duck + DUCK_STEP > DUCK_FULL ? DUCK_FULL : c->duck + DUCK_STEP);
        }
        pcm[i] = sat16(((int32_t)pcm[i] * c->duck) / 32768 + v);
    }
    return st;
}

/* The leading path starts the notice once the ring holds enough to ride out a poll interval. */
static int start(ohacp_dev_t *d)
{
    ohacp_dev_notice_t *n = &d->notice;
    uint32_t need = n->frames < RING ? n->frames : RING;
    int ok = 0;
    if (n->produced < need) {
        return 0;
    }
    ohacp_dev_lock(d);
    if (n->phase == OHACP_DEV_NOTICE_ARMED) {
        n->phase = OHACP_DEV_NOTICE_PLAYING;
        ok = 1;
    }
    ohacp_dev_unlock(d);
    return ok;
}

static void path(ohacp_dev_t *d, int16_t *pcm, size_t len, uint32_t rate_hz, uint8_t which)
{
    ohacp_dev_notice_t *n = &d->notice;
    uint8_t flags;
    int lead, st;
    if (!ohacp_dev_notice_available(d) || (rate_hz != 8000u && rate_hz != 16000u)) {
        return;
    }
    flags = d->cfg.caps->notice.flags;
    if ((flags & which) == 0u) {
        return;
    }
    lead = which == OHACP_NOTICECAP_UPLINK || (flags & OHACP_NOTICECAP_UPLINK) == 0u;
    if (n->phase == OHACP_DEV_NOTICE_ARMED && lead) {
        (void)start(d);
    }
    if (n->phase != OHACP_DEV_NOTICE_PLAYING &&
        (which == OHACP_NOTICECAP_UPLINK ? n->up.duck : n->dn.duck) >= DUCK_FULL) {
        return;
    }
    st = mix(d, which == OHACP_NOTICECAP_UPLINK ? &n->up : &n->dn, lead, pcm, len, rate_hz == 16000u);
    if (lead && st != NEXT_OK) {
        finish(d, st == NEXT_DRY ? (uint8_t)OHACP_NOTICE_INCOMPLETE
                  : which == OHACP_NOTICECAP_UPLINK ? (uint8_t)OHACP_NOTICE_PLAYED
                                                    : (uint8_t)OHACP_NOTICE_LOCAL_ONLY);
    }
}

void ohacp_dev_notice_uplink(ohacp_dev_t *d, int16_t *pcm, size_t n, uint32_t rate_hz)
{
    path(d, pcm, n, rate_hz, OHACP_NOTICECAP_UPLINK);
}

void ohacp_dev_notice_downlink(ohacp_dev_t *d, int16_t *pcm, size_t n, uint32_t rate_hz)
{
    path(d, pcm, n, rate_hz, OHACP_NOTICECAP_LOCAL);
}

#endif /* OHACP_CFG_RECORDING_NOTICE */
