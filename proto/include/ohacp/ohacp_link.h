/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Link packets (spec 2.4): 1-byte header [S E CH(2) LSEQ/TAG(4)] + fragment data.
 * The fragmenter splits one message into link packets; the reassembler rebuilds messages.
 * No allocation: reassembly buffers are supplied by the caller.
 */
#ifndef OHACP_LINK_H
#define OHACP_LINK_H

#include <stddef.h>
#include <stdint.h>

#define OHACP_LINK_S        0x80u
#define OHACP_LINK_E        0x40u
#define OHACP_LINK_HDR_LEN  1u

/* ---- Fragmenter ---- */

typedef struct {
    const uint8_t *msg;
    size_t len;
    size_t off;
    uint8_t ch;
    uint8_t done;
} ohacp_frag_t;

void ohacp_frag_init(ohacp_frag_t *f, uint8_t ch, const uint8_t *msg, size_t len);

/*
 * Writes the next link packet into out (out_cap = usable ATT length, i.e. ATT_MTU - 3, >= 2).
 * low4 is the LSEQ (device -> client) or TAG (client -> device) for this packet.
 * Returns the packet length, or 0 when the whole message has been emitted (or out_cap < 2).
 */
size_t ohacp_frag_next(ohacp_frag_t *f, uint8_t low4, uint8_t *out, size_t out_cap);

/* ---- Reassembler ---- */

typedef enum {
    OHACP_REASM_FROM_CLIENT = 0, /* device side: key = (CH, TAG), no LSEQ check */
    OHACP_REASM_FROM_DEVICE = 1  /* client side: key = CH, LSEQ continuity checked */
} ohacp_reasm_role_t;

typedef struct {
    uint8_t *buf;     /* caller-provided storage */
    uint16_t cap;     /* size of buf: the largest message accepted in this slot */
    uint16_t len;
    uint32_t stamp;   /* last use, for evicting the oldest unfinished message */
    uint8_t key;
    uint8_t active;
} ohacp_reasm_slot_t;

typedef struct {
    ohacp_reasm_slot_t *slots;
    uint8_t nslots;
    uint8_t role;
    uint8_t lseq_next;
    uint8_t lseq_valid;
    uint32_t clock;
} ohacp_reasm_t;

/* Result of ohacp_reasm_push. */
#define OHACP_REASM_PENDING   0  /* packet consumed, message not complete yet */
#define OHACP_REASM_COMPLETE  1  /* *out describes a complete message */
#define OHACP_REASM_DROPPED  (-1) /* something was discarded (see spec 2.4); the packet itself may
                                    have started a new message */

typedef struct {
    uint8_t ch;
    uint8_t low4;          /* TAG of the sender (device side) or LSEQ of the last packet */
    const uint8_t *data;   /* valid until the next ohacp_reasm_push call */
    size_t len;
    uint8_t dropped;       /* an unfinished message was discarded while processing this packet */
} ohacp_msg_view_t;

/* slots[i].buf and slots[i].cap must be set by the caller before init; all slots start idle. */
void ohacp_reasm_init(ohacp_reasm_t *r, ohacp_reasm_role_t role, ohacp_reasm_slot_t *slots,
                      uint8_t nslots);
/* Drops every unfinished message (for example on disconnection). */
void ohacp_reasm_reset(ohacp_reasm_t *r);
int ohacp_reasm_push(ohacp_reasm_t *r, const uint8_t *pkt, size_t len, ohacp_msg_view_t *out);

#endif /* OHACP_LINK_H */
