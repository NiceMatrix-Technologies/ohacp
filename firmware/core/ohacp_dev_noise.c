/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Noise control (spec 3.10, ADR-0013): GET/SET_NOISE_CONTROL, NOISE_STATE, the stored setting
 * (OHACP_SETTING_NOISE: version, listen, level, uplink_nr), the chip's listening mode through
 * port.noise_apply, and uplink noise reduction in the platform's call uplink.
 *
 * The audio-path side (uplink noise reduction, OpenANC engine) is in ohacp_dev_noise_audio.c;
 * the audio task only sets flags, events go out from ohacp_dev_poll (BLE task).
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

#if OHACP_CFG_NOISE_CONTROL

#define BLOB_VERSION 1u

int ohacp_dev_noise_available(const ohacp_dev_t *d)
{
    return d->cfg.caps != NULL && d->cfg.caps->has_noise;
}

/* The capabilities this build can honour: uplink noise reduction only when compiled in, the
 * listening modes only with the platform's hook. */
static ohacp_noise_cap_t usable_cap(const ohacp_dev_t *d)
{
    ohacp_noise_cap_t c = d->cfg.caps->noise;
    if (!OHACP_DEV_NR_UPLINK) {
        c.modes &= (uint8_t)~OHACP_NOISECAP_UPLINK_NR;
    }
    if (d->port.noise_apply == NULL) {
#if OHACP_DEV_ANC_ENGINE /* the engine provides the modes and levels it has parameters for */
        if (d->cfg.anc_count == 0u) {
            c.modes &= (uint8_t)~OHACP_NOISECAP_ANC;
        }
        if (d->cfg.transparency_count == 0u) {
            c.modes &= (uint8_t)~OHACP_NOISECAP_TRANSPARENCY;
        }
        c.anc_levels = d->cfg.anc_count > 1u ? d->cfg.anc_count : 0u;
        c.transparency_levels = d->cfg.transparency_count > 1u ? d->cfg.transparency_count : 0u;
#if OHACP_CFG_ANC_DEBUG
        ohacp_dev_anc_loaded_cap(d, &c);
#endif
#else
        c.modes &= (uint8_t)~(OHACP_NOISECAP_ANC | OHACP_NOISECAP_TRANSPARENCY);
#endif
    }
    return c;
}

static void send_state(ohacp_dev_t *d)
{
    uint8_t body[OHACP_NOISE_STATE_LEN];
    ohacp_wr_t w;
    ohacp_wr_init(&w, body, sizeof body);
    ohacp_noise_state_write(&w, &d->noise.st);
    ohacp_dev_event(d, OHACP_EV_NOISE_STATE, 0, body, sizeof body);
}

static void apply_listen(ohacp_dev_t *d)
{
#if OHACP_DEV_ANC_ENGINE
    if (d->port.noise_apply == NULL) {
        ohacp_dev_anc_apply(d);
        return;
    }
#endif
    if (d->port.noise_apply != NULL &&
        d->port.noise_apply(d->port.user, d->noise.st.listen, d->noise.st.level) != 0) {
        d->noise.st.flags |= OHACP_NOISEFLAG_ANC_STOPPED; /* the chip refused: report it */
    }
}

static int store(ohacp_dev_t *d)
{
    uint8_t blob[4];
    if (d->port.setting_store == NULL) {
        return 0; /* not persistent on this device, still applied */
    }
    blob[0] = BLOB_VERSION;
    blob[1] = d->noise.st.listen;
    blob[2] = d->noise.st.level;
    blob[3] = d->noise.st.uplink_nr;
    return d->port.setting_store(d->port.user, OHACP_SETTING_NOISE, blob, sizeof blob);
}

void ohacp_dev_noise_load(ohacp_dev_t *d)
{
    uint8_t blob[4];
    ohacp_noise_cap_t cap;
    int n;
    memset(&d->noise.st, 0, sizeof d->noise.st);
#if OHACP_DEV_ANC_ENGINE
    ohacp_dev_anc_init(d);
#endif
    if (!ohacp_dev_noise_available(d)) {
        return;
    }
    cap = usable_cap(d);
    if (d->port.setting_load != NULL &&
        (n = d->port.setting_load(d->port.user, OHACP_SETTING_NOISE, blob, sizeof blob)) == 4 &&
        blob[0] == BLOB_VERSION) {
        ohacp_noise_state_t s;
        memset(&s, 0, sizeof s);
        s.listen = blob[1];
        s.level = blob[2];
        s.uplink_nr = blob[3];
        if (ohacp_noise_check(&cap, &s) == OHACP_ST_OK) {
            d->noise.st = s; /* a setting the firmware no longer supports stays off */
        }
    }
    if (d->noise.st.listen != OHACP_LISTEN_OFF) {
        apply_listen(d);
    }
}

void ohacp_dev_noise_clear(ohacp_dev_t *d)
{
    if (!ohacp_dev_noise_available(d)) {
        return;
    }
    memset(&d->noise.st, 0, sizeof d->noise.st);
    (void)store(d);
    apply_listen(d);
    d->noise.pending = 1u;
}

void ohacp_dev_get_noise(ohacp_dev_t *d, const ohacp_req_t *q)
{
    uint8_t body[OHACP_NOISE_STATE_LEN];
    ohacp_wr_t w;
    if (!ohacp_dev_noise_available(d)) {
        ohacp_dev_respond(d, q, OHACP_ST_UNSUPPORTED, NULL, 0);
        return;
    }
    if (!ohacp_dev_check_body(d, q, 0, NULL, 0)) {
        return;
    }
    ohacp_wr_init(&w, body, sizeof body);
    ohacp_noise_state_write(&w, &d->noise.st);
    ohacp_dev_respond(d, q, OHACP_ST_OK, body, w.pos);
}

/* Takes a checked setting into effect. */
static void change(ohacp_dev_t *d, const ohacp_noise_state_t *req)
{
    ohacp_noise_state_t old = d->noise.st;
    ohacp_dev_lock(d); /* the audio task reads uplink_nr and the flags */
    d->noise.st.listen = req->listen;
    d->noise.st.level = req->level;
    d->noise.st.uplink_nr = req->uplink_nr;
    if (req->listen != old.listen || req->level != old.level) {
        d->noise.st.flags &= (uint8_t)~OHACP_NOISEFLAG_ANC_STOPPED;
    }
#if OHACP_DEV_NR_UPLINK
    if (d->noise.nr_rate != 0u) { /* running in this call: off fades to bypass now (the delay stays
                                   * to the call end); on resumes unless it was stopped */
        ohacp_nr_set_enabled(&d->noise.nr, req->uplink_nr);
    }
    if (req->uplink_nr &&
        !(d->noise.nr_rate != 0u && (ohacp_nr_status(&d->noise.nr) & OHACP_NR_ST_OVERRUN) != 0u)) {
        d->noise.st.flags &= (uint8_t)~OHACP_NOISEFLAG_UPLINK_NR_STOPPED; /* try again (next call) */
    }
#else
    if (req->uplink_nr) {
        d->noise.st.flags &= (uint8_t)~OHACP_NOISEFLAG_UPLINK_NR_STOPPED;
    }
#endif
    ohacp_dev_unlock(d);
    if (req->listen != old.listen || req->level != old.level) {
        apply_listen(d);
    }
}

#if OHACP_CFG_TWS
/* The setting of the other earbud. */
int ohacp_dev_noise_sync(ohacp_dev_t *d, uint8_t listen, uint8_t level, uint8_t uplink_nr)
{
    ohacp_noise_state_t req;
    ohacp_noise_cap_t cap;
    if (!ohacp_dev_noise_available(d)) {
        return 0;
    }
    memset(&req, 0, sizeof req);
    req.listen = listen;
    req.level = level;
    req.uplink_nr = uplink_nr;
    cap = usable_cap(d);
    if (ohacp_noise_check(&cap, &req) != OHACP_ST_OK) {
        return 0; /* not on this earbud */
    }
    change(d, &req);
    d->noise.pending = 1u;
    return store(d);
}
#endif

void ohacp_dev_set_noise(ohacp_dev_t *d, const ohacp_req_t *q)
{
    uint8_t body[OHACP_NOISE_STATE_LEN], st;
    ohacp_noise_state_t req, old;
    ohacp_noise_cap_t cap;
    ohacp_wr_t w;
    if (!ohacp_dev_noise_available(d)) {
        ohacp_dev_respond(d, q, OHACP_ST_UNSUPPORTED, NULL, 0);
        return;
    }
    if (ohacp_noise_set_read(q->body, q->body_len, &req) != OHACP_OK) {
        ohacp_dev_respond(d, q, OHACP_ST_INVALID_PARAM, NULL, 0);
        return;
    }
    cap = usable_cap(d);
    if ((st = ohacp_noise_check(&cap, &req)) != OHACP_ST_OK) {
        ohacp_dev_respond(d, q, st, NULL, 0);
        return;
    }
    old = d->noise.st;
    change(d, &req);
    ohacp_dev_tws_changed(d, 1u << OHACP_DEV_TWS_NOISE);
    if (store(d) != 0) {
        ohacp_dev_respond(d, q, OHACP_ST_INTERNAL_ERROR, NULL, 0); /* applied, not kept */
        return;
    }
    ohacp_wr_init(&w, body, sizeof body);
    ohacp_noise_state_write(&w, &d->noise.st);
    ohacp_dev_respond(d, q, OHACP_ST_OK, body, w.pos);
    if (memcmp(&old, &d->noise.st, sizeof old) != 0) {
        send_state(d);
    }
}

void ohacp_dev_noise_local(ohacp_dev_t *d, uint8_t listen, uint8_t level)
{
    if (!ohacp_dev_noise_available(d) || (listen == d->noise.st.listen && level == d->noise.st.level)) {
        return;
    }
    d->noise.st.listen = listen;
    d->noise.st.level = level;
    d->noise.st.flags &= (uint8_t)~OHACP_NOISEFLAG_ANC_STOPPED;
    (void)store(d); /* the chip already switched: only remember and tell */
    ohacp_dev_tws_changed(d, 1u << OHACP_DEV_TWS_NOISE);
    send_state(d);
}

void ohacp_dev_anc_stopped(ohacp_dev_t *d)
{
    if (ohacp_dev_noise_available(d)) {
        d->noise.st.flags |= OHACP_NOISEFLAG_ANC_STOPPED;
        d->noise.pending = 1u;
    }
}

void ohacp_dev_noise_poll(ohacp_dev_t *d)
{
#if OHACP_DEV_ANC_ENGINE
    ohacp_dev_anc_check(d);
#endif
    if (d->noise.pending) {
        d->noise.pending = 0u;
        send_state(d);
    }
}

#endif /* OHACP_CFG_NOISE_CONTROL */
