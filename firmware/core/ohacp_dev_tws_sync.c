/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * What both earbuds keep the same (ADR-0017): bindings, the capture policy, noise control, the
 * notice switch and the device settings. Each item counts its changes; the count is stored (OHACP_SETTING_TWS), so after
 * the earbuds were used apart the later change wins, a factory reset included. With equal counts
 * but different content the primary's wins.
 *
 * Content: bindings: the record of every slot (all zero: unused); policy: the stored setting,
 * nothing when off; noise control: listen, level, uplink_nr; notice: enabled;
 * settings: the entries of GET_SETTINGS.
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"

#if OHACP_CFG_TWS

#if OHACP_CFG_BIND_SLOTS * 20 + 5 > 168
#error "OHACP_DEV_TWS_MSG_MAX does not hold every binding slot"
#endif

#define BLOB_VERSION 1u
#define BLOB_LEN     (1u + 2u * OHACP_DEV_TWS_ITEMS)
#define POLICY_MAX   56u

void ohacp_dev_tws_item_write(ohacp_dev_t *d, uint8_t item, ohacp_wr_t *w)
{
    uint8_t buf[POLICY_MAX], i;
    if (item == OHACP_DEV_TWS_BINDINGS) {
        for (i = 0; i < OHACP_CFG_BIND_SLOTS; i++) {
            ohacp_dev_binding_rec(d, i, buf);
            ohacp_wr_bytes(w, buf, OHACP_BINDING_REC_LEN);
        }
        memset(buf, 0, sizeof buf);
    } else if (item == OHACP_DEV_TWS_POLICY) {
#if OHACP_DEV_AUTO
        int n = d->rec.policy_on ? d->port.setting_load(d->port.user, OHACP_SETTING_CAPTURE_POLICY, buf,
                                                        (uint16_t)sizeof buf)
                                 : 0;
        ohacp_wr_bytes(w, buf, n > 0 ? (size_t)n : 0u);
#endif
    } else if (item == OHACP_DEV_TWS_NOISE) {
#if OHACP_CFG_NOISE_CONTROL
        ohacp_wr_u8(w, d->noise.st.listen);
        ohacp_wr_u8(w, d->noise.st.level);
        ohacp_wr_u8(w, d->noise.st.uplink_nr);
#endif
    } else if (item == OHACP_DEV_TWS_NOTICE) {
#if OHACP_CFG_RECORDING_NOTICE
        ohacp_wr_u8(w, d->notice.st.enabled);
#endif
    } else {
#if OHACP_CFG_SETTINGS
        ohacp_dev_settings_write(d, w);
#endif
    }
}

static uint16_t sum(const uint8_t *p, size_t n)
{
    uint32_t h = 2166136261u;
    while (n-- > 0u) {
        h = (h ^ *p++) * 16777619u;
    }
    return (uint16_t)(h ^ (h >> 16));
}

uint16_t ohacp_dev_tws_item_sum(ohacp_dev_t *d, uint8_t item)
{
    uint8_t buf[OHACP_DEV_TWS_MSG_MAX];
    uint16_t s;
    ohacp_wr_t w;
    ohacp_wr_init(&w, buf, sizeof buf);
    ohacp_dev_tws_item_write(d, item, &w);
    s = sum(buf, w.pos);
    memset(buf, 0, sizeof buf);
    return s;
}

/* This earbud's item replaces the other's, which has this version and checksum. */
int ohacp_dev_tws_item_newer(ohacp_dev_t *d, uint8_t item, uint16_t ver, uint16_t s)
{
    int16_t ahead = (int16_t)(uint16_t)(d->tws.ver[item] - ver);
    return ahead > 0 || (ahead == 0 && d->tws.role == OHACP_TWS_PRIMARY &&
                         ohacp_dev_tws_item_sum(d, item) != s);
}

static void store_versions(ohacp_dev_t *d)
{
    uint8_t blob[BLOB_LEN], i;
    if (d->port.setting_store == NULL) {
        return; /* after a reboot the primary's items win */
    }
    blob[0] = BLOB_VERSION;
    for (i = 0; i < OHACP_DEV_TWS_ITEMS; i++) {
        ohacp_put_u16(blob + 1u + 2u * i, d->tws.ver[i]);
    }
    (void)d->port.setting_store(d->port.user, OHACP_SETTING_TWS, blob, (uint16_t)sizeof blob);
}

void ohacp_dev_tws_load(ohacp_dev_t *d)
{
    uint8_t blob[BLOB_LEN], i;
    if (d->port.setting_load == NULL ||
        d->port.setting_load(d->port.user, OHACP_SETTING_TWS, blob, (uint16_t)sizeof blob) != (int)BLOB_LEN ||
        blob[0] != BLOB_VERSION) {
        return;
    }
    for (i = 0; i < OHACP_DEV_TWS_ITEMS; i++) {
        d->tws.ver[i] = ohacp_get_u16(blob + 1u + 2u * i);
    }
}

void ohacp_dev_tws_changed(ohacp_dev_t *d, uint8_t items)
{
    uint8_t i;
    for (i = 0; i < OHACP_DEV_TWS_ITEMS; i++) {
        if ((items & (1u << i)) != 0u) {
            d->tws.ver[i]++;
            ohacp_dev_tws_send_item(d, i);
        }
    }
    store_versions(d);
}

static int apply(ohacp_dev_t *d, uint8_t item, const uint8_t *p, size_t len)
{
    if (item == OHACP_DEV_TWS_BINDINGS) {
        return len == (size_t)OHACP_CFG_BIND_SLOTS * OHACP_BINDING_REC_LEN ? ohacp_dev_bindings_sync(d, p) : -1;
    }
    if (item == OHACP_DEV_TWS_POLICY) {
        return ohacp_dev_policy_sync(d, p, len);
    }
    if (item == OHACP_DEV_TWS_NOISE) {
        return len == 3u ? ohacp_dev_noise_sync(d, p[0], p[1], p[2]) : 0;
    }
#if OHACP_CFG_SETTINGS
    if (item == OHACP_DEV_TWS_SETTINGS) {
        return ohacp_dev_settings_sync(d, p, len);
    }
#endif
    return item == OHACP_DEV_TWS_NOTICE && len == 1u ? ohacp_dev_notice_sync(d, p[0]) : 0;
}

void ohacp_dev_tws_item_read(ohacp_dev_t *d, uint8_t item, uint16_t ver, const uint8_t *p, size_t len)
{
    int16_t ahead = (int16_t)(uint16_t)(ver - d->tws.ver[item]);
    if (ahead < 0 || (ahead == 0 && (d->tws.role == OHACP_TWS_PRIMARY || ohacp_dev_tws_item_sum(d, item) == sum(p, len)))) {
        return;
    }
    if (apply(d, item, p, len) != 0) {
        return; /* not stored: the version stays behind, the next HELLO asks again */
    }
    d->tws.ver[item] = ver;
    store_versions(d);
}

#endif /* OHACP_CFG_TWS */
