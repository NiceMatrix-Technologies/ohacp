/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * WRITE_NOTICE_AUDIO (spec 5.11): the app writes the notice audio in consecutive chunks, never
 * during a call. The first chunk drops the current notice at once (a half-written clip must never
 * play); the last one is checked against the CRC by reading the flash back, which also proves
 * the writes landed.
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

#if OHACP_CFG_RECORDING_NOTICE

static int writable(const ohacp_dev_t *d)
{
    return (d->cfg.caps->notice.flags & OHACP_NOTICECAP_WRITABLE) != 0u && d->port.notice_read != NULL &&
           d->port.notice_write != NULL;
}

/* CRC of what the flash now holds: also proves the writes landed. */
static int readback_crc(ohacp_dev_t *d, uint32_t total, uint32_t *crc)
{
    uint8_t buf[OHACP_NOTICE_FRAME_BYTES];
    uint32_t off;
    *crc = 0u;
    for (off = 0; off < total; off += OHACP_NOTICE_FRAME_BYTES) {
        if (d->port.notice_read(d->port.user, off, buf, (uint16_t)sizeof buf) != 0) {
            return -1;
        }
        *crc = ohacp_crc32(*crc, buf, sizeof buf);
    }
    return 0;
}

void ohacp_dev_write_notice(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s)
{
    ohacp_dev_notice_t *n = &d->notice;
    ohacp_notice_write_t c;
    uint32_t crc;
    if (!ohacp_dev_notice_available(d) || !writable(d)) { /* only the firmware's own notice */
        ohacp_dev_respond(d, q, OHACP_ST_UNSUPPORTED, NULL, 0);
        return;
    }
    if ((s->permissions & OHACP_PERM_CONFIGURE) == 0u) {
        ohacp_dev_respond(d, q, OHACP_ST_NOT_PERMITTED, NULL, 0);
        return;
    }
    if (d->call.state != OHACP_CALL_IDLE) {
        ohacp_dev_respond(d, q, OHACP_ST_BAD_STATE, NULL, 0); /* never write flash during a call */
        return;
    }
    if (ohacp_notice_write_read(q->body, q->body_len, &c) != OHACP_OK || c.total == 0u ||
        ohacp_notice_ms(c.total) == 0u || c.total > ohacp_dev_notice_max_bytes(d) || c.data_len == 0u ||
        c.data_len > c.total - (c.offset <= c.total ? c.offset : c.total) || c.offset >= c.total ||
        (c.offset != 0u && (!n->w_active || c.offset != n->w_off || c.total != n->w_total ||
                            c.crc != n->w_crc || c.lang_len != n->w_lang_len ||
                            memcmp(c.lang, n->w_lang, c.lang_len) != 0))) {
        n->w_active = 0u;
        ohacp_dev_respond(d, q, OHACP_ST_INVALID_PARAM, NULL, 0);
        return;
    }
    if (c.offset == 0u) { /* a new clip: the old one is gone from now on (no built-in fallback:
                           * the user chose to replace it) */
        n->builtin = 0u;
        n->clip_bytes = 0u;
        n->st.clip_ms = 0u;
        n->st.clip_crc = 0u;
        n->st.flags = 0u;
        n->st.lang_len = 0u;
        (void)ohacp_dev_notice_store(d);
        n->w_active = 1u;
        n->w_off = 0u;
        n->w_total = c.total;
        n->w_crc = c.crc;
        n->w_lang_len = c.lang_len;
        memcpy(n->w_lang, c.lang, c.lang_len);
    }
    if (d->port.notice_write(d->port.user, c.offset, c.data, (uint16_t)c.data_len) != 0) {
        n->w_active = 0u;
        ohacp_dev_respond(d, q, OHACP_ST_INTERNAL_ERROR, NULL, 0);
        return;
    }
    n->w_off += (uint32_t)c.data_len;
    if (n->w_off < n->w_total) {
        ohacp_dev_respond(d, q, OHACP_ST_OK, NULL, 0);
        return;
    }
    n->w_active = 0u;
    if (readback_crc(d, n->w_total, &crc) != 0 || crc != n->w_crc) {
        ohacp_dev_respond(d, q, OHACP_ST_INVALID_PARAM, NULL, 0);
        return;
    }
    ohacp_dev_notice_use_clip(d, n->w_total, crc, n->w_lang, n->w_lang_len);
    if (ohacp_dev_notice_store(d) != 0) {
        ohacp_dev_respond(d, q, OHACP_ST_INTERNAL_ERROR, NULL, 0);
        return;
    }
    ohacp_dev_respond(d, q, OHACP_ST_OK, NULL, 0);
}

#endif /* OHACP_CFG_RECORDING_NOTICE */
