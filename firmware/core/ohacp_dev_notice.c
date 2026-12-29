/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Call recording notice, BLE-task side (spec 5.11, ADR-0015): the stored setting
 * (OHACP_SETTING_NOTICE: version, enabled, language, clip length and CRC), GET / SET_RECORDING_NOTICE,
 * arming the notice when a call recording starts, prefetching the audio for the
 * audio task, the 1 s start deadline and NOTICE_STATE. The notice never holds back or
 * stops the recording: recording comes first (spec 5.11 rule 2). WRITE_NOTICE_AUDIO is in
 * ohacp_dev_notice_write.c, the audio side in ohacp_dev_notice_audio.c.
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

#if OHACP_CFG_RECORDING_NOTICE

#define BLOB_VERSION  1u
#define BLOB_LEN      (3u + OHACP_NOTICE_LANG_MAX + 8u)
#define START_TIMEOUT 1000u /* ms from the call audio to the notice start (spec 5.11 rule 3) */

int ohacp_dev_notice_available(const ohacp_dev_t *d)
{
    return d->cfg.caps != NULL && d->cfg.caps->has_notice &&
           (d->port.notice_read != NULL || d->cfg.notice_builtin_len > 0u);
}

static uint8_t paths(const ohacp_dev_t *d)
{
    return (uint8_t)(d->cfg.caps->notice.flags & (OHACP_NOTICECAP_UPLINK | OHACP_NOTICECAP_LOCAL));
}

uint32_t ohacp_dev_notice_max_bytes(const ohacp_dev_t *d)
{
    uint32_t a = ohacp_notice_max_bytes((uint16_t)OHACP_CFG_NOTICE_MAX_MS);
    uint32_t b = ohacp_notice_max_bytes(d->cfg.caps->notice.max_ms);
    return a < b ? a : b;
}

int ohacp_dev_notice_store(ohacp_dev_t *d)
{
    uint8_t blob[BLOB_LEN];
    const ohacp_dev_notice_t *n = &d->notice;
    if (d->port.setting_store == NULL) {
        return 0;
    }
    memset(blob, 0, sizeof blob);
    blob[0] = BLOB_VERSION;
    blob[1] = n->st.enabled;
    blob[2] = n->builtin ? 0u : n->st.lang_len;
    memcpy(blob + 3, n->st.lang, blob[2]);
    ohacp_put_u32(blob + 3 + OHACP_NOTICE_LANG_MAX, n->builtin ? 0u : n->clip_bytes);
    ohacp_put_u32(blob + 7 + OHACP_NOTICE_LANG_MAX, n->builtin ? 0u : n->st.clip_crc);
    return d->port.setting_store(d->port.user, OHACP_SETTING_NOTICE, blob, sizeof blob);
}

/* The clip in effect: the app's (stored) or else the built-in one. */
void ohacp_dev_notice_use_clip(ohacp_dev_t *d, uint32_t bytes, uint32_t crc, const uint8_t *lang, uint8_t lang_len)
{
    ohacp_dev_notice_t *n = &d->notice;
    n->builtin = 0u;
    if (bytes == 0u && d->cfg.notice_builtin_len > 0u && ohacp_notice_ms(d->cfg.notice_builtin_len) > 0u) {
        const char *l = d->cfg.notice_builtin_lang != NULL ? d->cfg.notice_builtin_lang : "";
        n->builtin = 1u;
        bytes = d->cfg.notice_builtin_len;
        crc = ohacp_crc32(0, d->cfg.notice_builtin, bytes);
        lang = (const uint8_t *)l;
        for (lang_len = 0; lang_len < OHACP_NOTICE_LANG_MAX && l[lang_len] != '\0'; lang_len++) {
        }
    }
    n->clip_bytes = bytes;
    n->st.clip_ms = ohacp_notice_ms(bytes);
    n->st.clip_crc = bytes > 0u ? crc : 0u;
    n->st.flags = n->builtin ? (uint8_t)OHACP_NOTICEFLAG_BUILTIN : 0u;
    n->st.lang_len = bytes > 0u ? lang_len : 0u;
    if (n->st.lang_len > 0u) {
        memcpy(n->st.lang, lang, n->st.lang_len);
    }
}

void ohacp_dev_notice_load(ohacp_dev_t *d)
{
    uint8_t blob[BLOB_LEN];
    memset(&d->notice, 0, sizeof d->notice);
    if (!ohacp_dev_notice_available(d)) {
        return;
    }
    if (d->port.setting_load != NULL &&
        d->port.setting_load(d->port.user, OHACP_SETTING_NOTICE, blob, sizeof blob) == (int)BLOB_LEN &&
        blob[0] == BLOB_VERSION && blob[2] <= OHACP_NOTICE_LANG_MAX) {
        uint32_t bytes = ohacp_get_u32(blob + 3 + OHACP_NOTICE_LANG_MAX);
        if (d->port.notice_read == NULL || bytes > ohacp_dev_notice_max_bytes(d) || ohacp_notice_ms(bytes) == 0u) {
            bytes = 0u;
        }
        ohacp_dev_notice_use_clip(d, bytes, ohacp_get_u32(blob + 7 + OHACP_NOTICE_LANG_MAX), blob + 3, blob[2]);
        /* two earbuds share the switch, not the audio: on without audio is reported per call */
        d->notice.st.enabled = (uint8_t)(blob[1] == 1u && (OHACP_CFG_TWS || d->notice.clip_bytes > 0u));
        return;
    }
    ohacp_dev_notice_use_clip(d, 0u, 0u, NULL, 0u);
}

void ohacp_dev_notice_clear(ohacp_dev_t *d)
{
    if (!ohacp_dev_notice_available(d)) {
        return;
    }
    d->notice.st.enabled = 0u;
    d->notice.w_active = 0u;
    ohacp_dev_notice_use_clip(d, 0u, 0u, NULL, 0u); /* back to the built-in notice, if any */
    (void)ohacp_dev_notice_store(d);
}

static void respond_state(ohacp_dev_t *d, const ohacp_req_t *q)
{
    uint8_t body[OHACP_NOTICE_STATE_MIN + OHACP_NOTICE_LANG_MAX];
    ohacp_wr_t w;
    ohacp_wr_init(&w, body, sizeof body);
    ohacp_notice_state_write(&w, &d->notice.st);
    ohacp_dev_respond(d, q, OHACP_ST_OK, body, w.pos);
}

void ohacp_dev_get_notice(ohacp_dev_t *d, const ohacp_req_t *q)
{
    if (!ohacp_dev_notice_available(d)) {
        ohacp_dev_respond(d, q, OHACP_ST_UNSUPPORTED, NULL, 0);
        return;
    }
    if (ohacp_dev_check_body(d, q, 0, NULL, 0)) {
        respond_state(d, q);
    }
}

void ohacp_dev_set_notice(ohacp_dev_t *d, const ohacp_req_t *q, ohacp_dev_session_t *s)
{
    uint8_t on;
    if (!ohacp_dev_notice_available(d)) {
        ohacp_dev_respond(d, q, OHACP_ST_UNSUPPORTED, NULL, 0);
        return;
    }
    if ((s->permissions & OHACP_PERM_CONFIGURE) == 0u) {
        ohacp_dev_respond(d, q, OHACP_ST_NOT_PERMITTED, NULL, 0);
        return;
    }
    if (q->body_len < 1u || q->body[0] > 1u) {
        ohacp_dev_respond(d, q, OHACP_ST_INVALID_PARAM, NULL, 0);
        return;
    }
    on = q->body[0];
    if (on && d->notice.clip_bytes == 0u) {
        ohacp_dev_respond(d, q, OHACP_ST_BAD_STATE, NULL, 0); /* nothing to play */
        return;
    }
    d->notice.st.enabled = on;
    if (ohacp_dev_notice_store(d) != 0) {
        ohacp_dev_respond(d, q, OHACP_ST_INTERNAL_ERROR, NULL, 0); /* applied, not kept */
        return;
    }
    ohacp_dev_tws_changed(d, 1u << OHACP_DEV_TWS_NOTICE);
    respond_state(d, q);
}

#if OHACP_CFG_TWS
/* The switch of the other earbud (the notice audio is not copied between them). */
int ohacp_dev_notice_sync(ohacp_dev_t *d, uint8_t on)
{
    if (!ohacp_dev_notice_available(d)) {
        return 0;
    }
    d->notice.st.enabled = on != 0u;
    return ohacp_dev_notice_store(d);
}
#endif

static int call_layout(uint8_t layout)
{
    return layout == OHACP_LAYOUT_UPLINK || layout == OHACP_LAYOUT_DOWNLINK || layout == OHACP_LAYOUT_DUAL ||
           layout == OHACP_LAYOUT_MIX;
}

void ohacp_dev_notice_seg_start(ohacp_dev_t *d)
{
    ohacp_dev_notice_t *n = &d->notice;
    if (!ohacp_dev_notice_available(d) || !n->st.enabled || n->played_call ||
        !call_layout(d->rec.cap.cfg.layout)) {
        return;
    }
    n->played_call = 1u;
    if (d->rec.cap.reason == OHACP_SEGSTART_TWS_SWITCH) {
        return; /* once per call: it was the other earbud's turn */
    }
    n->recording_id = d->rec.id;
    n->arm_ms = ohacp_dev_now(d);
    n->fetch_off = 0u;
    n->produced = 0u;
    n->frames = n->clip_bytes / OHACP_NOTICE_FRAME_BYTES;
    memset(&n->up, 0, sizeof n->up);
    memset(&n->dn, 0, sizeof n->dn);
    n->up.duck = 32767u;
    n->dn.duck = 32767u;
    if (n->clip_bytes == 0u) {
        n->phase = OHACP_DEV_NOTICE_DONE;
        n->result = OHACP_NOTICE_NO_AUDIO;
        n->report = 1u;
        return;
    }
    n->phase = OHACP_DEV_NOTICE_ARMED;
}

void ohacp_dev_notice_call(ohacp_dev_t *d, uint8_t state)
{
    ohacp_dev_notice_t *n = &d->notice;
    if (state != OHACP_CALL_IDLE || !ohacp_dev_notice_available(d)) {
        return;
    }
    ohacp_dev_lock(d);
    if (n->phase == OHACP_DEV_NOTICE_PLAYING) {
        n->result = OHACP_NOTICE_INCOMPLETE;
        n->report = 1u;
    }
    n->phase = OHACP_DEV_NOTICE_IDLE;
    n->played_call = 0u; /* the next call gets its own notice */
    ohacp_dev_unlock(d);
}

/* Fills the ring ahead of the leading path (uplink when the device has it, else downlink). */
static void prefetch(ohacp_dev_t *d)
{
    ohacp_dev_notice_t *n = &d->notice;
    uint32_t lead = (paths(d) & OHACP_NOTICECAP_UPLINK) != 0u ? n->up.frame : n->dn.frame;
    while (n->fetch_off < n->clip_bytes && n->produced - lead < (uint32_t)OHACP_CFG_NOTICE_FRAMES) {
        uint8_t frame[OHACP_NOTICE_FRAME_BYTES];
        if (n->builtin) {
            memcpy(frame, d->cfg.notice_builtin + n->fetch_off, sizeof frame);
        } else if (d->port.notice_read(d->port.user, n->fetch_off, frame, (uint16_t)sizeof frame) != 0) {
            return; /* the audio side runs dry and reports INCOMPLETE, or the start deadline passes */
        }
        ohacp_dev_lock(d); /* the trailing path copies frames under the lock */
        memcpy(n->ring[n->produced % (uint32_t)OHACP_CFG_NOTICE_FRAMES], frame, sizeof frame);
        n->produced++;
        ohacp_dev_unlock(d);
        n->fetch_off += OHACP_NOTICE_FRAME_BYTES;
    }
}

static void send_report(ohacp_dev_t *d)
{
    uint8_t body[OHACP_NOTICE_EVT_LEN];
    ohacp_notice_evt_t e;
    ohacp_wr_t w;
    e.recording_id = d->notice.recording_id;
    e.result = d->notice.result;
    ohacp_wr_init(&w, body, sizeof body);
    ohacp_notice_evt_write(&w, &e);
    ohacp_dev_event(d, OHACP_EV_NOTICE_STATE, 0, body, sizeof body);
}

void ohacp_dev_notice_poll(ohacp_dev_t *d)
{
    ohacp_dev_notice_t *n = &d->notice;
    if (!ohacp_dev_notice_available(d)) {
        return;
    }
    if (n->phase == OHACP_DEV_NOTICE_ARMED || n->phase == OHACP_DEV_NOTICE_PLAYING) {
        prefetch(d);
    }
    ohacp_dev_lock(d);
    if (n->phase == OHACP_DEV_NOTICE_ARMED && (uint32_t)(ohacp_dev_now(d) - n->arm_ms) >= START_TIMEOUT) {
        n->phase = OHACP_DEV_NOTICE_DONE;
        n->result = OHACP_NOTICE_UNAVAILABLE;
        n->report = 1u;
    }
    ohacp_dev_unlock(d);
    if (n->report) {
        n->report = 0u;
        send_report(d);
    }
}

#endif /* OHACP_CFG_RECORDING_NOTICE */
