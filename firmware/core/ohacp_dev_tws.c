/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Two earbuds as one device (ADR-0017): roles, and the messages between the earbuds. What is
 * waiting to be sent is only a bit per message type; the message is written from the state of the
 * moment when the platform takes it, so a slow link never delivers something outdated.
 *
 * Messages: version u8 (1), type u8, then
 *   HELLO   device_id 8, role u8, STORAGE_LOST u32, per item: version u16, checksum u16
 *   ITEM    item u8, version u16, content (ohacp_dev_tws_sync.c)
 *   REC     recording state (ohacp_dev_tws_rec.c)
 *   ACK     binding slot u8, body of that client's ACK_COMMIT
 *   DELETE  binding slot u8, recording id u32
 * A message of another version is ignored: the earbuds then work on their own until both run the
 * same firmware.
 */
#include <string.h>

#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"

#if OHACP_CFG_TWS

#define MSG_VERSION 1u

enum { MSG_HELLO = 1, MSG_ITEM, MSG_REC, MSG_ACK, MSG_DELETE };

/* ohacp_dev_tws_t.send, sent in this order: bits 1-5 are the items */
#define SEND_HELLO  0x01u
#define SEND_ITEM0  0x02u
#define SEND_REC    0x40u
#define SEND_ACK    0x80u
#define SEND_DELETE 0x100u

void ohacp_dev_tws_send_rec(ohacp_dev_t *d)
{
    d->tws.send |= SEND_REC;
}

void ohacp_dev_tws_send_item(ohacp_dev_t *d, uint8_t item)
{
    d->tws.send |= (uint16_t)(SEND_ITEM0 << item);
}

static void write_hello(ohacp_dev_t *d, ohacp_wr_t *w)
{
    uint8_t i;
    ohacp_wr_bytes(w, d->cfg.device_id, sizeof d->cfg.device_id);
    ohacp_wr_u8(w, d->tws.role);
#if OHACP_DEV_ARCHIVE
    ohacp_wr_u32(w, ohacp_dev_archive_lost(d));
#else
    ohacp_wr_u32(w, 0u);
#endif
    for (i = 0; i < OHACP_DEV_TWS_ITEMS; i++) {
        ohacp_wr_u16(w, d->tws.ver[i]);
        ohacp_wr_u16(w, ohacp_dev_tws_item_sum(d, i));
    }
}

/* Writes the message for one send bit; leaves w with only the header if there is nothing to say. */
static void write_msg(ohacp_dev_t *d, uint16_t bit, ohacp_wr_t *w)
{
    ohacp_dev_tws_t *t = &d->tws;
    uint8_t type = bit == SEND_HELLO    ? MSG_HELLO
                   : bit == SEND_REC    ? MSG_REC
                   : bit == SEND_ACK    ? MSG_ACK
                   : bit == SEND_DELETE ? MSG_DELETE
                                        : MSG_ITEM;
    ohacp_wr_u8(w, MSG_VERSION);
    ohacp_wr_u8(w, type);
    if (type == MSG_HELLO) {
        write_hello(d, w);
    } else if (type == MSG_REC) {
        ohacp_dev_tws_rec_write(d, w);
#if OHACP_DEV_SPOOL
    } else if (type == MSG_ACK) {
        ohacp_wr_u8(w, t->ack_slot);
        ohacp_wr_bytes(w, t->ack, t->ack_len);
    } else if (type == MSG_DELETE) {
        if (t->ndel > 0u) {
            ohacp_wr_u8(w, t->del_slot[0]);
            ohacp_wr_u32(w, t->del[0]);
        }
#endif
    } else {
        uint8_t item = 0;
        while ((uint16_t)(SEND_ITEM0 << item) != bit) {
            item++;
        }
        ohacp_wr_u8(w, item);
        ohacp_wr_u16(w, t->ver[item]);
        ohacp_dev_tws_item_write(d, item, w);
    }
}

void ohacp_dev_tws_poll(ohacp_dev_t *d, uint32_t now)
{
    ohacp_dev_tws_t *t = &d->tws;
    uint8_t msg[OHACP_DEV_TWS_MSG_MAX];
    uint16_t bit;
    ohacp_wr_t w;
    ohacp_dev_tws_rec_poll(d, now);
    while (t->link && t->send != 0u && d->port.tws_send != NULL) {
        for (bit = SEND_HELLO; (t->send & bit) == 0u; bit = (uint16_t)(bit << 1)) {
        }
        if (bit != SEND_HELLO && !t->peer) {
            break; /* everything else only to the other earbud of this pair */
        }
        ohacp_wr_init(&w, msg, sizeof msg);
        write_msg(d, bit, &w);
        if (!w.err && w.pos > 2u && d->port.tws_send(d->port.user, msg, (uint16_t)w.pos) != 0) {
            break; /* not taken now: written again on the next poll */
        }
#if OHACP_DEV_SPOOL
        if (bit == SEND_DELETE && t->ndel > 0u) {
            t->ndel--;
            memmove(t->del, t->del + 1, t->ndel * sizeof t->del[0]);
            memmove(t->del_slot, t->del_slot + 1, t->ndel);
            if (t->ndel > 0u) {
                continue;
            }
        }
#endif
        t->send &= (uint16_t)~bit;
    }
    memset(msg, 0, sizeof msg); /* may have held keys */
}

void ohacp_dev_tws_link(ohacp_dev_t *d, int up)
{
    ohacp_dev_tws_t *t = &d->tws;
    if (t->link == (uint8_t)(up != 0)) {
        return;
    }
    t->link = (uint8_t)(up != 0);
    if (!up && d->rec.state == OHACP_RECSTATE_STOPPED) {
        t->at_ms = ohacp_dev_now(d); /* what is known of the call gets old from here on */
    }
    t->peer = 0;
    t->known = 0;
    /* items and the recording state follow the other HELLO; acknowledgements wait for the link */
    t->send = (uint16_t)((t->send & (SEND_ACK | SEND_DELETE)) | (up ? SEND_HELLO : 0u));
}

static void on_hello(ohacp_dev_t *d, ohacp_rd_t *r)
{
    ohacp_dev_tws_t *t = &d->tws;
    const uint8_t *id = ohacp_rd_bytes(r, sizeof d->cfg.device_id);
    uint8_t i, again;
    (void)ohacp_rd_u8(r); /* role: for diagnosis */
    if (r->err || memcmp(id, d->cfg.device_id, sizeof d->cfg.device_id) != 0) {
        t->peer = 0; /* not the other half of this pair */
        return;
    }
    again = t->peer;
    t->peer = 1;
    t->peer_lost = ohacp_rd_u32(r);
    for (i = 0; i < OHACP_DEV_TWS_ITEMS; i++) {
        uint16_t ver = ohacp_rd_u16(r), sum = ohacp_rd_u16(r);
        if (!r->err && ohacp_dev_tws_item_newer(d, i, ver, sum)) {
            ohacp_dev_tws_send_item(d, i);
        }
    }
    if (t->role == OHACP_TWS_PRIMARY) {
        ohacp_dev_tws_send_rec(d);
    }
    if (!again) {
        t->send |= SEND_HELLO; /* it may have connected later than ours was sent */
    }
}

void ohacp_dev_tws_receive(ohacp_dev_t *d, const uint8_t *msg, size_t len)
{
    ohacp_dev_tws_t *t = &d->tws;
    ohacp_rd_t r;
    uint8_t type;
    if (len < 2u || msg[0] != MSG_VERSION) {
        return;
    }
    type = msg[1];
    ohacp_rd_init(&r, msg + 2, len - 2u);
    if (!t->link) {
        ohacp_dev_tws_link(d, 1); /* the message overtook the platform's link event */
    }
    if (type == MSG_HELLO) {
        on_hello(d, &r);
    } else if (!t->peer) {
        return;
    } else if (type == MSG_ITEM) {
        uint8_t item = ohacp_rd_u8(&r);
        uint16_t ver = ohacp_rd_u16(&r);
        if (!r.err && item < OHACP_DEV_TWS_ITEMS) {
            ohacp_dev_tws_item_read(d, item, ver, msg + 5, len - 5u);
        }
    } else if (type == MSG_REC) {
        if (ohacp_dev_tws_rec_read(d, msg + 2, len - 2u)) {
            t->send &= (uint16_t)~SEND_REC; /* what this earbud had to say before is outdated */
        }
#if OHACP_DEV_SPOOL
    } else if (type == MSG_ACK) {
        uint8_t slot = ohacp_rd_u8(&r);
        if (!r.err) {
            ohacp_dev_tws_part_acked(d, slot, msg + 3, len - 3u);
        }
    } else if (type == MSG_DELETE) {
        uint8_t slot = ohacp_rd_u8(&r);
        uint32_t id = ohacp_rd_u32(&r);
        if (!r.err) {
            ohacp_dev_tws_part_deleted(d, slot, id);
        }
#endif
    }
}

void ohacp_dev_tws_role(ohacp_dev_t *d, uint8_t role)
{
    ohacp_dev_tws_t *t = &d->tws;
    if (role == t->role) {
        return;
    }
    if (role == OHACP_TWS_SECONDARY) {
        ohacp_dev_measure_stop(d, OHACP_SEGEND_CAPTURE_LOST, OHACP_RECREASON_ERROR, NULL); /* of this earbud only */
        ohacp_dev_disconnected(d); /* sessions are not moved (spec 2.2) */
        ohacp_dev_tws_hand_over(d);
        t->role = role;
        ohacp_dev_tws_send_rec(d);
    } else {
        t->role = OHACP_TWS_PRIMARY;
        ohacp_dev_tws_take_over(d);
    }
    if (t->link) {
        t->send |= SEND_HELLO; /* equal versions with different content: the primary's wins */
    }
}

#if OHACP_DEV_SPOOL
/* A client acknowledged frames (body: its ACK_COMMIT) of a recording the other earbud may have a
 * part of. Only the last one counts: it repeats the earlier ones. */
void ohacp_dev_tws_acked(ohacp_dev_t *d, uint8_t slot, const uint8_t *body, size_t len)
{
    if (len <= sizeof d->tws.ack) {
        memcpy(d->tws.ack, body, len);
        d->tws.ack_slot = slot;
        d->tws.ack_len = (uint8_t)len;
        d->tws.send |= SEND_ACK;
    }
}

void ohacp_dev_tws_deleted(ohacp_dev_t *d, uint8_t slot, uint32_t id)
{
    ohacp_dev_tws_t *t = &d->tws;
    if (t->ndel < OHACP_DEV_TWS_DEL_MAX) { /* more: the client deletes them there itself later */
        t->del_slot[t->ndel] = slot;
        t->del[t->ndel++] = id;
        t->send |= SEND_DELETE;
    }
}
#endif

#endif /* OHACP_CFG_TWS */
