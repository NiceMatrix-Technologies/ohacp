/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * ANC_LOAD (spec 3.13, ADR-0014, development firmware only): a signed set of OpenANC parameters in
 * RAM, in place of one listening level. The signature says who may load; the hard checks of
 * ohacp_anc_params_ok() keep out parameters that amplify without bound, whoever signed them.
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

#if OHACP_CFG_ANC_DEBUG
#include "ohacp/ohacp_anc_block.h" /* dsp/, which other firmware may not have */

int ohacp_dev_debug_available(const ohacp_dev_t *d)
{
    return ohacp_dev_noise_available(d) && d->port.noise_apply == NULL && d->cfg.anc_design_key != NULL &&
#if OHACP_DEV_ANC_MEASURE
           (ohacp_dev_measure_available(d) || !ohacp_dev_archive_ready(d) ||
            (d->cfg.features & OHACP_FEAT_OFFLINE) == 0u) &&
#endif
           (d->cfg.features & OHACP_FEAT_ANC_DEBUG) != 0u;
}

const ohacp_anc_params_t *ohacp_dev_anc_loaded(const ohacp_dev_t *d, uint8_t listen, uint8_t level)
{
    const ohacp_dev_debug_t *g = &d->debug;
    return g->level != 0u && g->listen == listen && g->level == (level > 0u ? level : 1u) ? &g->slot[g->cur] : NULL;
}

/* Adds the loaded level to what this build can switch to. */
void ohacp_dev_anc_loaded_cap(const ohacp_dev_t *d, ohacp_noise_cap_t *c)
{
    const ohacp_dev_debug_t *g = &d->debug;
    uint8_t *levels = g->listen == OHACP_LISTEN_ANC ? &c->anc_levels : &c->transparency_levels;
    if (g->level == 0u) {
        return;
    }
    c->modes |= g->listen == OHACP_LISTEN_ANC ? OHACP_NOISECAP_ANC : OHACP_NOISECAP_TRANSPARENCY;
    if (g->level > 1u && g->level > *levels) {
        *levels = g->level;
    }
}

static int signature_ok(const ohacp_dev_t *d, size_t len)
{
    ohacp_aes128_t aes;
    ohacp_cmac_t c;
    uint8_t mac[OHACP_ANC_BLOCK_MAC];
    ohacp_aes128_init(&aes, d->cfg.anc_design_key);
    ohacp_cmac_init(&c, &aes);
    ohacp_cmac_update(&c, d->debug.block, len);
    ohacp_cmac_final(&c, mac);
    return ohacp_ct_equal(mac, d->debug.block + len, sizeof mac);
}

/* The whole block is here: checks it and takes it into effect. Returns the status to answer. */
static uint8_t load(ohacp_dev_t *d)
{
    ohacp_dev_debug_t *g = &d->debug;
    size_t len = (size_t)g->total - OHACP_ANC_BLOCK_MAC;
    ohacp_anc_block_hdr_t h;
    ohacp_noise_state_t want, old = d->noise.st;
    ohacp_anc_params_t p;
    if (!signature_ok(d, len)) {
        return OHACP_ST_NOT_PERMITTED;
    }
    memset(&want, 0, sizeof want);
    if (ohacp_anc_block_read(g->block, len, &h, &p) != 0 || !ohacp_anc_params_ok(&p, OHACP_CFG_ANC_LOAD_LIMIT_MAX) ||
        h.listen == OHACP_LISTEN_OFF || h.level == 0u) {
        return OHACP_ST_INVALID_PARAM;
    }
    want.listen = h.listen;
    want.level = h.level;
    if (ohacp_noise_check(&d->cfg.caps->noise, &want) != OHACP_ST_OK) {
        return OHACP_ST_INVALID_PARAM; /* not one of the declared levels */
    }
    ohacp_anc_select(&d->noise.anc, NULL); /* from here on the engine takes neither slot */
    g->cur = d->noise.anc.p == &g->slot[0] ? 1u : 0u;
    g->slot[g->cur] = p;
    g->listen = h.listen;
    g->level = h.level;
    ohacp_dev_lock(d);
    d->noise.st.listen = h.listen;
    d->noise.st.level = h.level;
    d->noise.st.flags &= (uint8_t)~OHACP_NOISEFLAG_ANC_STOPPED;
    ohacp_dev_unlock(d);
    ohacp_dev_anc_apply(d);
    if (memcmp(&old, &d->noise.st, sizeof old) != 0) {
        d->noise.pending = 1u; /* NOISE_STATE */
    }
    return OHACP_ST_OK;
}

void ohacp_dev_anc_load(ohacp_dev_t *d, const ohacp_req_t *q, const ohacp_dev_session_t *s)
{
    ohacp_dev_debug_t *g = &d->debug;
    ohacp_anc_load_t a;
    ohacp_wr_t w;
    uint8_t body[OHACP_NOISE_STATE_LEN], st;
    if (!ohacp_dev_debug_available(d)) {
        ohacp_dev_respond(d, q, OHACP_ST_UNSUPPORTED, NULL, 0);
        return;
    }
    if ((s->permissions & OHACP_PERM_CONFIGURE) == 0u) {
        ohacp_dev_respond(d, q, OHACP_ST_NOT_PERMITTED, NULL, 0);
        return;
    }
    if (d->call.state != OHACP_CALL_IDLE || ohacp_dev_measuring(d)) {
        ohacp_dev_respond(d, q, OHACP_ST_BAD_STATE, NULL, 0);
        return;
    }
    if (ohacp_anc_load_read(q->body, q->body_len, &a) != OHACP_OK ||
        (a.offset != 0u && (a.offset != g->have || a.total != g->total))) {
        g->have = 0;
        g->total = 0;
        ohacp_dev_respond(d, q, OHACP_ST_INVALID_PARAM, NULL, 0);
        return;
    }
    memcpy(g->block + a.offset, a.data, a.len);
    g->have = (uint16_t)(a.offset + a.len);
    g->total = a.total;
    if (g->have < g->total) {
        ohacp_dev_respond(d, q, OHACP_ST_OK, NULL, 0);
        return;
    }
    st = load(d);
    g->have = 0;
    g->total = 0;
    ohacp_wr_init(&w, body, sizeof body);
    ohacp_noise_state_write(&w, &d->noise.st);
    ohacp_dev_respond(d, q, st, body, st == OHACP_ST_OK ? w.pos : 0u);
}

#endif /* OHACP_CFG_ANC_DEBUG */
