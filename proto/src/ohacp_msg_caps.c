/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp/ohacp_msg_caps.h"

#include <string.h>

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"
#include "ohacp/ohacp_tlv.h"

void ohacp_caps_init(ohacp_caps_t *c)
{
    memset(c, 0, sizeof *c);
    c->vendor_id = 0xFFFFu;
    c->tier = OHACP_TIER_NONE;
}

static void copy_str(char *dst, const ohacp_tlv_t *t)
{
    size_t n = t->len < OHACP_CAPS_STR_MAX ? t->len : OHACP_CAPS_STR_MAX;
    if (n > 0u) {
        memcpy(dst, t->val, n);
    }
    dst[n] = '\0';
}

static int need(const ohacp_tlv_t *t, uint8_t n)
{
    return t->len >= n ? OHACP_OK : OHACP_E_MALFORMED;
}

static int read_tlv(const ohacp_tlv_t *t, ohacp_caps_t *c)
{
    ohacp_codec_cap_t *k;
    switch (t->num) {
    case OHACP_TLV_BRAND: copy_str(c->brand, t); return OHACP_OK;
    case OHACP_TLV_MODEL: copy_str(c->model, t); return OHACP_OK;
    case OHACP_TLV_FW_VERSION: copy_str(c->fw_version, t); return OHACP_OK;
    case OHACP_TLV_CHIP: copy_str(c->chip, t); return OHACP_OK;
    case OHACP_TLV_SDK_VERSION:
        if (need(t, 4u) != OHACP_OK) return OHACP_E_MALFORMED;
        c->has_sdk_version = 1u;
        c->sdk_major = t->val[0];
        c->sdk_minor = t->val[1];
        c->sdk_patch = ohacp_get_u16(t->val + 2);
        return OHACP_OK;
    case OHACP_TLV_VENDOR_ID:
        if (need(t, 2u) != OHACP_OK) return OHACP_E_MALFORMED;
        c->vendor_id = ohacp_get_u16(t->val);
        return OHACP_OK;
    case OHACP_TLV_CODEC_CAP:
        if (need(t, OHACP_CODEC_CAP_LEN) != OHACP_OK) return OHACP_E_MALFORMED;
        if (c->ncodecs >= OHACP_CODEC_CAPS_MAX) return OHACP_OK;
        k = &c->codecs[c->ncodecs++];
        k->codec = t->val[0];
        k->rates = t->val[1];
        k->layouts = t->val[2];
        k->durations = t->val[3];
        k->min_kbps = t->val[4];
        k->max_kbps = t->val[5];
        k->flags = t->val[6];
        return OHACP_OK;
    case OHACP_TLV_BUFFER_CAP:
        if (need(t, OHACP_BUFFER_CAP_LEN) != OHACP_OK) return OHACP_E_MALFORMED;
        c->has_buffer = 1u;
        c->ram_bytes = ohacp_get_u32(t->val);
        c->spool_bytes = ohacp_get_u32(t->val + 4);
        c->archive_bytes = ohacp_get_u32(t->val + 8);
        return OHACP_OK;
    case OHACP_TLV_LINK_BUDGET:
        if (need(t, OHACP_LINK_BUDGET_LEN) != OHACP_OK) return OHACP_E_MALFORMED;
        c->has_link_budget = 1u;
        c->call_kbps = ohacp_get_u16(t->val);
        c->idle_kbps = ohacp_get_u16(t->val + 2);
        return OHACP_OK;
    case OHACP_TLV_NOISE_CAP:
        if (need(t, OHACP_NOISE_CAP_LEN) != OHACP_OK) return OHACP_E_MALFORMED;
        c->has_noise = 1u;
        c->noise.modes = t->val[0];
        c->noise.anc_levels = t->val[1];
        c->noise.transparency_levels = t->val[2];
        return OHACP_OK;
    case OHACP_TLV_NOTICE_CAP:
        if (need(t, OHACP_NOTICE_CAP_LEN) != OHACP_OK) return OHACP_E_MALFORMED;
        c->has_notice = 1u;
        c->notice.flags = t->val[0];
        c->notice.max_ms = ohacp_get_u16(t->val + 1);
        return OHACP_OK;
    case OHACP_TLV_ACTION_CAP:
        if (need(t, 2u) != OHACP_OK) return OHACP_E_MALFORMED;
        c->actions = t->val[0];
        c->find_parts = t->val[1];
        return OHACP_OK;
    case OHACP_TLV_BIND_SLOTS:
        if (need(t, 1u) != OHACP_OK) return OHACP_E_MALFORMED;
        c->bind_slots = t->val[0];
        return OHACP_OK;
    case OHACP_TLV_TIER:
        if (need(t, 1u) != OHACP_OK) return OHACP_E_MALFORMED;
        c->tier = t->val[0];
        return OHACP_OK;
    default:
        return t->critical ? OHACP_E_UNSUPPORTED : OHACP_OK;
    }
}

int ohacp_caps_read_page(const uint8_t *body, size_t len, ohacp_caps_t *c)
{
    ohacp_tlv_iter_t it;
    ohacp_tlv_t t;
    int rc;
    if (len < 2u) {
        return OHACP_E_MALFORMED;
    }
    c->last_page = body[0];
    c->more = body[1] != 0u;
    ohacp_tlv_iter_init(&it, body + 2, len - 2u);
    while ((rc = ohacp_tlv_next(&it, &t)) == 1) {
        int r = read_tlv(&t, c);
        if (r != OHACP_OK) {
            return r;
        }
    }
    return rc < 0 ? OHACP_E_MALFORMED : OHACP_OK;
}

int ohacp_caps_read_settings(const uint8_t *body, size_t len, uint8_t *buf, size_t cap, uint16_t *used)
{
    ohacp_tlv_iter_t it;
    ohacp_tlv_t t;
    int rc;
    if (len < 2u) {
        return OHACP_E_MALFORMED;
    }
    ohacp_tlv_iter_init(&it, body + 2, len - 2u);
    while ((rc = ohacp_tlv_next(&it, &t)) == 1) {
        ohacp_setting_t s, known;
        if (t.num != OHACP_TLV_SETTING_CAP) {
            continue;
        }
        if (t.len < 1u) {
            return OHACP_E_MALFORMED;
        }
        s.id = t.val[0];
        s.len = (uint8_t)(t.len - 1u);
        s.val = t.val + 1;
        if (ohacp_setting_cap_valid(&s) && !ohacp_setting_find(buf, *used, s.id, &known) &&
            *used + 2u + s.len <= cap) {
            ohacp_wr_t w;
            ohacp_wr_init(&w, buf + *used, cap - *used);
            ohacp_setting_write(&w, s.id, s.val, s.len);
            *used = (uint16_t)(*used + w.pos);
        }
    }
    return rc < 0 ? OHACP_E_MALFORMED : OHACP_OK;
}

static void put_str(ohacp_wr_t *w, uint8_t num, const char *s)
{
    size_t n = strlen(s);
    if (n > 0u) {
        ohacp_tlv_put(w, num, 0, s, (uint8_t)(n < OHACP_CAPS_STR_MAX ? n : OHACP_CAPS_STR_MAX));
    }
}

void ohacp_caps_write_page(ohacp_wr_t *w, uint8_t page, uint8_t more, const ohacp_caps_t *c)
{
    uint8_t v[OHACP_BUFFER_CAP_LEN];
    uint8_t i;
    ohacp_wr_u8(w, page);
    ohacp_wr_u8(w, more);
    put_str(w, OHACP_TLV_BRAND, c->brand);
    put_str(w, OHACP_TLV_MODEL, c->model);
    put_str(w, OHACP_TLV_FW_VERSION, c->fw_version);
    put_str(w, OHACP_TLV_CHIP, c->chip);
    if (c->has_sdk_version) {
        v[0] = c->sdk_major;
        v[1] = c->sdk_minor;
        ohacp_put_u16(v + 2, c->sdk_patch);
        ohacp_tlv_put(w, OHACP_TLV_SDK_VERSION, 0, v, 4u);
    }
    ohacp_put_u16(v, c->vendor_id);
    ohacp_tlv_put(w, OHACP_TLV_VENDOR_ID, 0, v, 2u);
    for (i = 0; i < c->ncodecs && i < OHACP_CODEC_CAPS_MAX; i++) {
        const ohacp_codec_cap_t *k = &c->codecs[i];
        v[0] = k->codec;
        v[1] = k->rates;
        v[2] = k->layouts;
        v[3] = k->durations;
        v[4] = k->min_kbps;
        v[5] = k->max_kbps;
        v[6] = k->flags;
        ohacp_tlv_put(w, OHACP_TLV_CODEC_CAP, 0, v, OHACP_CODEC_CAP_LEN);
    }
    if (c->has_buffer) {
        ohacp_put_u32(v, c->ram_bytes);
        ohacp_put_u32(v + 4, c->spool_bytes);
        ohacp_put_u32(v + 8, c->archive_bytes);
        ohacp_tlv_put(w, OHACP_TLV_BUFFER_CAP, 0, v, OHACP_BUFFER_CAP_LEN);
    }
    if (c->has_link_budget) {
        ohacp_put_u16(v, c->call_kbps);
        ohacp_put_u16(v + 2, c->idle_kbps);
        ohacp_tlv_put(w, OHACP_TLV_LINK_BUDGET, 0, v, OHACP_LINK_BUDGET_LEN);
    }
    if (c->bind_slots != 0u) {
        ohacp_tlv_put(w, OHACP_TLV_BIND_SLOTS, 0, &c->bind_slots, 1u);
    }
    if (c->has_noise) {
        v[0] = c->noise.modes;
        v[1] = c->noise.anc_levels;
        v[2] = c->noise.transparency_levels;
        ohacp_tlv_put(w, OHACP_TLV_NOISE_CAP, 0, v, OHACP_NOISE_CAP_LEN);
    }
    if (c->has_notice) {
        v[0] = c->notice.flags;
        ohacp_put_u16(v + 1, c->notice.max_ms);
        ohacp_tlv_put(w, OHACP_TLV_NOTICE_CAP, 0, v, OHACP_NOTICE_CAP_LEN);
    }
    if (c->tier != OHACP_TIER_NONE) {
        ohacp_tlv_put(w, OHACP_TLV_TIER, 0, &c->tier, 1u);
    }
}

void ohacp_caps_write_settings(ohacp_wr_t *w, const ohacp_caps_t *c)
{
    ohacp_setting_iter_t it;
    ohacp_setting_t s;
    uint8_t v[2];
    ohacp_setting_iter_init(&it, c->settings, c->settings_len);
    while (ohacp_setting_next(&it, &s) == 1) {
        ohacp_wr_u8(w, OHACP_TLV_SETTING_CAP);
        ohacp_wr_u8(w, (uint8_t)(1u + s.len));
        ohacp_wr_u8(w, s.id);
        ohacp_wr_bytes(w, s.val, s.len);
    }
    if (c->actions != 0u) {
        v[0] = c->actions;
        v[1] = c->find_parts;
        ohacp_tlv_put(w, OHACP_TLV_ACTION_CAP, 0, v, 2u);
    }
}

const ohacp_codec_cap_t *ohacp_caps_codec(const ohacp_caps_t *c, uint8_t codec)
{
    uint8_t i;
    for (i = 0; i < c->ncodecs; i++) {
        if (c->codecs[i].codec == codec) {
            return &c->codecs[i];
        }
    }
    return NULL;
}

static int bit(uint8_t mask, uint8_t code)
{
    return code < 8u && (mask & (1u << code)) != 0u;
}

int ohacp_caps_supports(const ohacp_caps_t *c, const ohacp_stream_config_t *cfg)
{
    const ohacp_codec_cap_t *k = ohacp_caps_codec(c, cfg->codec);
    if (k == NULL || !bit(k->rates, cfg->rate) || !bit(k->layouts, cfg->layout) ||
        !bit(k->durations, cfg->duration)) {
        return 0;
    }
    if (k->max_kbps != 0u && (cfg->kbps < k->min_kbps || cfg->kbps > k->max_kbps)) {
        return 0;
    }
    return 1;
}
