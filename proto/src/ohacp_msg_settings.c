/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp/ohacp_msg_settings.h"

#include <string.h>

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

void ohacp_setting_iter_init(ohacp_setting_iter_t *it, const uint8_t *list, size_t len)
{
    it->p = list;
    it->left = len;
}

int ohacp_setting_next(ohacp_setting_iter_t *it, ohacp_setting_t *out)
{
    if (it->left == 0u) {
        return 0;
    }
    if (it->left < 2u || it->left - 2u < it->p[1]) {
        it->left = 0;
        return OHACP_E_MALFORMED;
    }
    out->id = it->p[0];
    out->len = it->p[1];
    out->val = it->p + 2;
    it->p += 2u + out->len;
    it->left -= 2u + out->len;
    return 1;
}

int ohacp_setting_find(const uint8_t *list, size_t len, uint8_t id, ohacp_setting_t *out)
{
    ohacp_setting_iter_t it;
    ohacp_setting_iter_init(&it, list, len);
    while (ohacp_setting_next(&it, out) == 1) {
        if (out->id == id) {
            return 1;
        }
    }
    return 0;
}

void ohacp_setting_write(ohacp_wr_t *w, uint8_t id, const uint8_t *val, uint8_t len)
{
    ohacp_wr_u8(w, id);
    ohacp_wr_u8(w, len);
    ohacp_wr_bytes(w, val, len);
}

static uint8_t bits(uint32_t v)
{
    uint8_t n = 0;
    for (; v != 0u; v &= v - 1u) {
        n++;
    }
    return n;
}

static int all_different(const uint8_t *p, uint8_t n)
{
    uint8_t i, k;
    for (i = 0; i < n; i++) {
        for (k = 0; k < i; k++) {
            if (p[i] == p[k]) {
                return 0;
            }
        }
    }
    return 1;
}

int ohacp_setting_cap_valid(const ohacp_setting_t *c)
{
    const uint8_t *p = c->val;
    uint8_t i;
    switch (c->id) {
    case OHACP_SET_EQ_PRESET:
    case OHACP_SET_AUTO_OFF:
        return c->len >= 2u && c->len <= 16u && all_different(p, c->len);
    case OHACP_SET_EQ_CUSTOM: /* max_db u8, then the centre frequency of each band, rising */
        if (c->len < 3u || (c->len & 1u) == 0u || c->len > 1u + 2u * OHACP_EQ_BANDS_MAX || p[0] == 0u || p[0] > 24u) {
            return 0;
        }
        for (i = 3u; i < c->len; i = (uint8_t)(i + 2u)) {
            if (ohacp_get_u16(p + i) <= ohacp_get_u16(p + i - 2)) {
                return 0;
            }
        }
        return ohacp_get_u16(p + 1) >= 20u && ohacp_get_u16(p + c->len - 2) <= 20000u;
    case OHACP_SET_KEYS: /* gestures u8, functions u32 */
        return c->len == 5u && p[0] != 0u && p[0] < (1u << OHACP_GESTURES_MAX) && bits(ohacp_get_u32(p + 1)) >= 2u;
    case OHACP_SET_WEAR_DETECTION:
    case OHACP_SET_LOW_LATENCY:
    case OHACP_SET_MULTIPOINT:
        return c->len == 0u;
    case OHACP_SET_PROMPT_VOLUME:
        return c->len == 1u && p[0] >= 1u && p[0] <= 100u;
    case OHACP_SET_PROMPT_LANGUAGE: /* language tags separated by commas */
        if (c->len < 5u || c->len > 200u || p[0] == ',' || p[c->len - 1u] == ',') {
            return 0;
        }
        for (i = 0; i < c->len; i++) {
            if (!((p[i] >= 'a' && p[i] <= 'z') || (p[i] >= 'A' && p[i] <= 'Z') || (p[i] >= '0' && p[i] <= '9') ||
                  p[i] == '-' || (p[i] == ',' && p[i - 1u] != ','))) {
                return 0;
            }
        }
        return memchr(p, ',', c->len) != NULL;
    case OHACP_SET_NAME:
        return c->len == 1u && p[0] >= 8u && p[0] <= OHACP_SETTING_VALUE_MAX;
    default:
        return 0;
    }
}

/* UTF-8 without control characters. */
static int text_ok(const uint8_t *p, uint8_t len)
{
    uint8_t i = 0, more;
    while (i < len) {
        uint8_t c = p[i++];
        if (c < 0x20u || c == 0x7Fu || (c >= 0x80u && c < 0xC2u) || c > 0xF4u) {
            return 0;
        }
        more = c < 0x80u ? 0u : c < 0xE0u ? 1u : c < 0xF0u ? 2u : 3u;
        if (more > 0u && i < len && ((c == 0xE0u && p[i] < 0xA0u) || (c == 0xEDu && p[i] > 0x9Fu) ||
                                     (c == 0xF0u && p[i] < 0x90u) || (c == 0xF4u && p[i] > 0x8Fu) ||
                                     (c == 0xC2u && p[i] < 0xA0u))) { /* overlong, surrogate, beyond, control */
            return 0;
        }
        for (; more > 0u; more--) {
            if (i >= len || (p[i++] & 0xC0u) != 0x80u) {
                return 0;
            }
        }
    }
    return len > 0u;
}

int ohacp_setting_valid(const ohacp_setting_t *c, const ohacp_setting_t *v)
{
    uint8_t i;
    if (v->id != c->id) {
        return 0;
    }
    switch (c->id) {
    case OHACP_SET_EQ_PRESET:
    case OHACP_SET_AUTO_OFF:
        return v->len == 1u && memchr(c->val, v->val[0], c->len) != NULL;
    case OHACP_SET_EQ_CUSTOM: /* one gain per band, i8 in half dB */
        for (i = 0; i < v->len; i++) {
            uint8_t g = v->val[i] < 0x80u ? v->val[i] : (uint8_t)(0u - v->val[i]);
            if (g > 2u * c->val[0]) {
                return 0;
            }
        }
        return v->len == (c->len - 1u) / 2u;
    case OHACP_SET_KEYS: /* per gesture: left, right */
        for (i = 0; i < v->len; i++) {
            if (v->val[i] > 31u || ((ohacp_get_u32(c->val + 1) >> v->val[i]) & 1u) == 0u) {
                return 0;
            }
        }
        return v->len == 2u * bits(c->val[0]);
    case OHACP_SET_PROMPT_VOLUME:
        return v->len == 1u && v->val[0] <= c->val[0];
    case OHACP_SET_PROMPT_LANGUAGE: { /* index */
        uint8_t n = 1;
        for (i = 0; i < c->len; i++) {
            n = (uint8_t)(n + (c->val[i] == ','));
        }
        return v->len == 1u && v->val[0] < n;
    }
    case OHACP_SET_NAME:
        return v->len <= c->val[0] && text_ok(v->val, v->len);
    default: /* on / off */
        return v->len == 1u && v->val[0] <= 1u;
    }
}

int ohacp_setting_link(uint8_t id)
{
    return id == OHACP_SET_MULTIPOINT || id == OHACP_SET_LOW_LATENCY || id == OHACP_SET_NAME;
}

void ohacp_device_state_write(ohacp_wr_t *w, const ohacp_device_state_t *in)
{
    uint8_t i;
    for (i = 0; i < 3u; i++) {
        ohacp_wr_u8(w, in->part[i].level);
        ohacp_wr_u8(w, in->part[i].state);
    }
}

int ohacp_device_state_read(const uint8_t *body, size_t len, ohacp_device_state_t *out)
{
    uint8_t i;
    if (len < OHACP_DEVICE_STATE_LEN) {
        return OHACP_E_MALFORMED;
    }
    for (i = 0; i < 3u; i++) {
        out->part[i].level = body[2u * i];
        out->part[i].state = body[2u * i + 1u];
        if (out->part[i].level > 100u) {
            out->part[i].level = OHACP_LEVEL_UNKNOWN;
        }
    }
    return OHACP_OK;
}
