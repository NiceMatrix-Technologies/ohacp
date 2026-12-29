/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* ohacp-periph state file: the emulated earphone's non-volatile memory (identity, bindings,
 * device settings such as the capture policy, change counts of a pair, recording identifiers). Older
 * versions still load. */
#include <stdio.h>
#include <string.h>

#include "periph.h"

#define STATE_MAGIC   "OHPS"
#define STATE_VERSION 4u
#define STATE_LEN_V1  (4u + 1u + 8u + OHACP_CFG_BIND_SLOTS * (1u + OHACP_BINDING_REC_LEN))
#define STATE_LEN_V2  (STATE_LEN_V1 + 1u + PERIPH_SETTING_MAX)
#define TWS_MAX       16u
#define STATE_LEN_V3  (STATE_LEN_V2 + 1u + TWS_MAX)
#define ID_MAX        8u
#define STATE_LEN     (STATE_LEN_V3 + 1u + ID_MAX)

/* ---- state file: magic, version, device_id, per slot: used u8 + record; v2: setting length u8
 * (0xFF none) + PERIPH_SETTING_MAX bytes; v3: the same for the change counts of a pair;
 * v4: the same for the recording identifiers ---- */

int periph_state_save(periph_t *p)
{
    uint8_t buf[STATE_LEN], *w = buf;
    char tmp[1024];
    FILE *f;
    unsigned i;
    if (p->cfg.state_path == NULL) {
        return 0;
    }
    memcpy(w, STATE_MAGIC, 4);
    w[4] = STATE_VERSION;
    memcpy(w + 5, p->device_id, 8);
    w += 13;
    for (i = 0; i < OHACP_CFG_BIND_SLOTS; i++) {
        *w++ = p->bound[i];
        memcpy(w, p->bindings[i], OHACP_BINDING_REC_LEN);
        w += OHACP_BINDING_REC_LEN;
    }
    *w++ = p->setting_len < 0 ? 0xFFu : (uint8_t)p->setting_len;
    memcpy(w, p->setting, PERIPH_SETTING_MAX);
    w += PERIPH_SETTING_MAX;
    *w++ = p->tws_setting_len < 0 ? 0xFFu : (uint8_t)p->tws_setting_len;
    memcpy(w, p->tws_setting, TWS_MAX);
    w += TWS_MAX;
    *w++ = p->id_setting_len < 0 ? 0xFFu : (uint8_t)p->id_setting_len;
    memcpy(w, p->id_setting, ID_MAX);
    if (snprintf(tmp, sizeof tmp, "%s.tmp", p->cfg.state_path) >= (int)sizeof tmp ||
        (f = fopen(tmp, "wb")) == NULL) {
        return -1;
    }
    if (fwrite(buf, 1, sizeof buf, f) != sizeof buf) {
        (void)fclose(f);
        return -1;
    }
    if (fclose(f) != 0) {
        return -1;
    }
#ifdef _WIN32
    (void)remove(p->cfg.state_path); /* there rename() does not replace a file */
#endif
    if (rename(tmp, p->cfg.state_path) != 0) {
        return -1;
    }
    return 0;
}

int periph_state_load(periph_t *p)
{
    uint8_t buf[STATE_LEN];
    const uint8_t *r = buf + 13;
    FILE *f;
    size_t n;
    unsigned i;
    if (p->cfg.state_path == NULL || (f = fopen(p->cfg.state_path, "rb")) == NULL) {
        return -1;
    }
    n = fread(buf, 1, sizeof buf, f);
    (void)fclose(f);
    if (n < STATE_LEN_V1 || memcmp(buf, STATE_MAGIC, 4) != 0 ||
        !((buf[4] == 1u && n == STATE_LEN_V1) || (buf[4] == 2u && n == STATE_LEN_V2) ||
          (buf[4] == 3u && n == STATE_LEN_V3) || (buf[4] == STATE_VERSION && n == sizeof buf))) {
        return -1;
    }
    memcpy(p->device_id, buf + 5, 8);
    for (i = 0; i < OHACP_CFG_BIND_SLOTS; i++) {
        p->bound[i] = r[0] != 0u;
        memcpy(p->bindings[i], r + 1, OHACP_BINDING_REC_LEN);
        r += 1u + OHACP_BINDING_REC_LEN;
    }
    p->setting_len = -1;
    p->tws_setting_len = -1;
    p->id_setting_len = -1;
    if (buf[4] >= 2u && r[0] <= PERIPH_SETTING_MAX) {
        p->setting_len = r[0];
        memcpy(p->setting, r + 1, PERIPH_SETTING_MAX);
    }
    r += 1u + PERIPH_SETTING_MAX;
    if (buf[4] >= 3u && r[0] <= TWS_MAX) {
        p->tws_setting_len = r[0];
        memcpy(p->tws_setting, r + 1, TWS_MAX);
    }
    r += 1u + TWS_MAX;
    if (buf[4] >= 4u && r[0] <= ID_MAX) {
        p->id_setting_len = r[0];
        memcpy(p->id_setting, r + 1, ID_MAX);
    }
    return 0;
}

int periph_setting_load(void *user, uint8_t key, uint8_t *buf, uint16_t cap)
{
    periph_t *p = user;
    if (key == OHACP_SETTING_NOTICE) {
        return periph_notice_setting(p, buf, cap);
    }
    if (key == OHACP_SETTING_NOISE) {
        if (p->noise_setting_len < 0 || p->noise_setting_len > cap) {
            return -1;
        }
        memcpy(buf, p->noise_setting, (size_t)p->noise_setting_len);
        return p->noise_setting_len;
    }
    if (key == OHACP_SETTING_TWS && p->tws_setting_len >= 0 && p->tws_setting_len <= cap) {
        memcpy(buf, p->tws_setting, (size_t)p->tws_setting_len);
        return p->tws_setting_len;
    }
    if (key == OHACP_SETTING_RECORDING_ID && p->id_setting_len >= 0 && p->id_setting_len <= cap) {
        memcpy(buf, p->id_setting, (size_t)p->id_setting_len);
        return p->id_setting_len;
    }
    if (key != OHACP_SETTING_CAPTURE_POLICY || p->setting_len < 0 || p->setting_len > cap) {
        return -1;
    }
    memcpy(buf, p->setting, (size_t)p->setting_len);
    return p->setting_len;
}

int periph_setting_store(void *user, uint8_t key, const uint8_t *data, uint16_t len)
{
    periph_t *p = user;
    if (key == OHACP_SETTING_NOTICE) {
        return periph_notice_setting_store(p, data, len);
    }
    if (key == OHACP_SETTING_NOISE && len <= sizeof p->noise_setting) {
        memcpy(p->noise_setting, data, len);
        p->noise_setting_len = len;
        return 0;
    }
    if (key == OHACP_SETTING_TWS && len <= sizeof p->tws_setting) {
        memcpy(p->tws_setting, data, len);
        p->tws_setting_len = len;
        return periph_state_save(p);
    }
    if (key == OHACP_SETTING_RECORDING_ID && len <= sizeof p->id_setting) {
        memcpy(p->id_setting, data, len);
        p->id_setting_len = len;
        return periph_state_save(p);
    }
    if (key != OHACP_SETTING_CAPTURE_POLICY || len > PERIPH_SETTING_MAX) {
        return -1;
    }
    memcpy(p->setting, data, len);
    p->setting_len = len;
    return periph_state_save(p);
}
