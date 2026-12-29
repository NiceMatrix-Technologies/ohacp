/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Call recording notice in the emulator (spec 5.11): the notice audio the app writes and the
 * notice setting live in memory (gone when the emulator quits), and each notice result is shown
 * on the console. The notice is mixed into the synthetic uplink (periph_capture.c), so it is
 * heard in UPLINK, DUAL and MIX recordings; a DOWNLINK-only recording never runs the uplink
 * path, and the earphone reports UNAVAILABLE, as a chip whose uplink is not running.
 */
#include <string.h>

#include "ohacp/ohacp_registry.h"
#include "periph.h"

void periph_notice_caps(periph_t *p)
{
    p->caps.has_notice = 1;
    p->caps.notice.flags = OHACP_NOTICECAP_UPLINK | OHACP_NOTICECAP_WRITABLE;
    p->caps.notice.max_ms = OHACP_CFG_NOTICE_MAX_MS;
    p->notice_setting_len = -1;
}

int periph_notice_read(void *user, uint32_t off, uint8_t *buf, uint16_t n)
{
    periph_t *p = user;
    if (off > sizeof p->notice_audio || n > sizeof p->notice_audio - off) {
        return -1;
    }
    memcpy(buf, p->notice_audio + off, n);
    return 0;
}

int periph_notice_write(void *user, uint32_t off, const uint8_t *data, uint16_t n)
{
    periph_t *p = user;
    if (off > sizeof p->notice_audio || n > sizeof p->notice_audio - off) {
        return -1;
    }
    memcpy(p->notice_audio + off, data, n);
    return 0;
}

int periph_notice_setting(periph_t *p, uint8_t *buf, uint16_t cap)
{
    if (p->notice_setting_len < 0 || p->notice_setting_len > cap) {
        return -1;
    }
    memcpy(buf, p->notice_setting, (size_t)p->notice_setting_len);
    return p->notice_setting_len;
}

int periph_notice_setting_store(periph_t *p, const uint8_t *data, uint16_t len)
{
    if (len > sizeof p->notice_setting) {
        return -1;
    }
    memcpy(p->notice_setting, data, len);
    p->notice_setting_len = len;
    return 0;
}

void periph_notice_tick(periph_t *p)
{
#if OHACP_CFG_RECORDING_NOTICE
    static const char *const names[] = {"played into the uplink", "played to the wearer only",
                                        "not played: no notice audio",
                                        "not played: the uplink path did not run", "cut short"};
    const ohacp_dev_notice_t *n = &p->dev.notice;
    if (n->phase == OHACP_DEV_NOTICE_DONE && !p->notice_shown) {
        p->notice_shown = 1;
        periph_logf(p, "* Recording notice: %s", n->result < 5u ? names[n->result] : "?");
    } else if (n->phase != OHACP_DEV_NOTICE_DONE) {
        p->notice_shown = 0;
    }
#else
    (void)p;
#endif
}
