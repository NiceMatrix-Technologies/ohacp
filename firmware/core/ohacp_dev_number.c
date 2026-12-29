/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Number of the other party (spec 5.12, ADR-0018). The platform passes the number of the active
 * call; the recording that captures the call takes it over, once, and only from its first call. It
 * is stored, copied to the other earbud and deleted with the recording, and leaves the device only
 * encrypted for a session that may read the recording: every app on the phone sees the messages.
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_auth.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"

#if OHACP_CFG_CALL_NUMBER

void ohacp_dev_set_call_number(ohacp_dev_t *d, uint8_t direction, const char *number, size_t len)
{
    ohacp_call_number_t n;
    size_t i;
    n.direction = direction <= OHACP_CALLDIR_OUTGOING ? direction : OHACP_CALLDIR_UNKNOWN;
    n.len = 0;
    for (i = 0; i < len; i++) {
        uint8_t c = (uint8_t)number[i];
        if (c == ' ' || c == '-' || c == '.' || c == '(' || c == ')' || c == '/') {
            continue;
        }
        if (n.len == OHACP_CALL_NUMBER_MAX || !ohacp_call_number_valid(&c, 1)) {
            return; /* a name, an address: not a number */
        }
        n.number[n.len++] = c;
    }
    if (n.len > 0u) {
        d->rec.call_number = n;
        ohacp_dev_number_poll(d);
    }
}

void ohacp_dev_number_start(ohacp_dev_t *d)
{
    d->rec.number.len = 0;
    d->rec.number_closed = 0;
}

/* The recording's table entry takes the number over. Under the lock. */
void ohacp_dev_number_stored(ohacp_dev_t *d)
{
    ohacp_dev_srec_t *e = ohacp_dev_store_cur(d);
    if (e == NULL || d->rec.number.len == 0u) {
        return;
    }
    e->number = d->rec.number;
#if OHACP_DEV_ARCHIVE
    if ((e->arc & OHACP_DEV_ARC_ON) != 0u) {
        e->arc |= OHACP_DEV_ARC_NUMBER;
    }
#endif
}

void ohacp_dev_number_poll(ohacp_dev_t *d)
{
    ohacp_dev_rec_t *r = &d->rec;
    if (r->call_number.len == 0u || r->number.len != 0u || r->number_closed || !r->capturing ||
        r->state == OHACP_RECSTATE_STOPPED || ohacp_dev_is_secondary(d)) {
        return;
    }
    ohacp_dev_lock(d);
    r->number = r->call_number;
    ohacp_dev_number_stored(d);
    ohacp_dev_unlock(d);
    ohacp_dev_number_tell(d, 0);
    ohacp_dev_tws_send_rec(d);
}

void ohacp_dev_number_call(ohacp_dev_t *d)
{
    if (d->call.state != OHACP_CALL_IDLE) {
        return;
    }
    memset(&d->rec.call_number, 0, sizeof d->rec.call_number);
    if (d->rec.next_segment > 0u) {
        d->rec.number_closed = 1;
    }
}

static void encrypt(const ohacp_dev_session_t *s, uint32_t id, ohacp_call_number_t *n)
{
    ohacp_number_crypt(&s->sk, id, n->number, n->len);
}

/* The controller, or a session that may read the stored recording (spec 6.9). */
static int may_know(ohacp_dev_t *d, const ohacp_dev_session_t *s)
{
    const ohacp_dev_srec_t *e = ohacp_dev_store_cur(d);
    return d->rec.controller == s->id || (e != NULL && ohacp_dev_store_access(d, e, s));
}

void ohacp_dev_number_tell(ohacp_dev_t *d, uint8_t only)
{
    uint8_t i;
    if (d->rec.number.len == 0u || d->rec.state == OHACP_RECSTATE_STOPPED) {
        return;
    }
    for (i = 0; i < OHACP_CFG_MAX_SESSIONS; i++) {
        const ohacp_dev_session_t *s = &d->sessions[i];
        ohacp_call_number_t n = d->rec.number;
        uint8_t body[5u + OHACP_CALL_NUMBER_MAX];
        ohacp_wr_t w;
        if (s->id == 0u || (only != 0u && s->id != only) || !may_know(d, s)) {
            continue;
        }
        encrypt(s, d->rec.id, &n);
        ohacp_wr_init(&w, body, sizeof body);
        ohacp_wr_u32(&w, d->rec.id);
        ohacp_call_number_write(&w, &n);
        ohacp_dev_event(d, OHACP_EV_CALL_NUMBER, s->id, body, w.pos);
    }
}

size_t ohacp_dev_number_info(ohacp_dev_session_t *s, const ohacp_dev_srec_t *e, uint8_t *buf, size_t cap)
{
    ohacp_call_number_t n = e->number;
    ohacp_wr_t w;
    if (n.len == 0u) {
        return 0;
    }
    encrypt(s, e->id, &n);
    ohacp_wr_init(&w, buf, cap);
    ohacp_call_number_tlv(&w, &n);
    return w.err ? 0u : w.pos;
}

size_t ohacp_dev_number_put(const ohacp_call_number_t *n, uint8_t *out)
{
    out[0] = n->direction;
    memcpy(out + 1, n->number, n->len);
    return 1u + n->len;
}

void ohacp_dev_number_get(ohacp_call_number_t *n, const uint8_t *in, size_t len)
{
    if (ohacp_call_number_read(in, len, n) != OHACP_OK || !ohacp_call_number_valid(n->number, n->len)) {
        n->len = 0;
    }
}

#else

void ohacp_dev_set_call_number(ohacp_dev_t *d, uint8_t direction, const char *number, size_t len)
{
    (void)d;
    (void)direction;
    (void)number;
    (void)len;
}

#endif /* OHACP_CFG_CALL_NUMBER */
