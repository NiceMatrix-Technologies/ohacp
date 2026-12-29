/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Two earbuds as one device (spec 2.2, 5.8 "Earbud role switch", ADR-0017; OHACP_CFG_TWS). Both
 * earbuds run the core. The primary serves the phone and records; the secondary only follows, so
 * that after a role switch the same recording goes on there.
 *
 * Integration (BLE task, like every call except capture; none of them blocks):
 *   - the link between the earbuds is up / gone  -> ohacp_dev_tws_link()
 *   - a message of the other earbud arrived      -> ohacp_dev_tws_receive()
 *   - this earbud became primary or secondary    -> ohacp_dev_tws_role(), at boot and on changes
 *   - a role switch is about to happen           -> ohacp_dev_tws_prepare() until it returns 1,
 *                                                   then switch at once (optional: less is missing)
 *   - port.tws_send sends one message to the other earbud (reliable, in order, encrypted: it
 *     carries binding keys)
 * At a role switch the platform drops the BLE link to the phone, and calls
 * ohacp_dev_set_call_state() on both earbuds as the call moves. Both earbuds need the same
 * device_id, BLE identity address, bonding keys and GATT table (spec 2.2), and component left / right.
 */
#ifndef OHACP_DEV_TWS_H
#define OHACP_DEV_TWS_H

#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_dev_rec.h"
#include "ohacp_config.h"

#define OHACP_TWS_PRIMARY   0u /* the default: a single earphone is its own primary */
#define OHACP_TWS_SECONDARY 1u

/* Largest message given to port.tws_send. */
#define OHACP_DEV_TWS_MSG_MAX 168u

#define OHACP_DEV_TWS_ITEMS   5u   /* bindings, capture policy, noise control, notice switch, settings */
#define OHACP_DEV_TWS_ACK_MAX 128u
#define OHACP_DEV_TWS_DEL_MAX 4u

/* State of the link to the other earbud (opaque; part of ohacp_dev_t). */
typedef struct {
    uint8_t role;              /* OHACP_TWS_* */
    uint8_t link;              /* the other earbud is connected */
    uint8_t peer;              /* its HELLO arrived and it belongs to this pair */
    uint16_t send;             /* messages waiting to be sent, bit per type */
    uint16_t ver[OHACP_DEV_TWS_ITEMS]; /* counts changes of each item: the newer one wins */
    uint32_t peer_lost;        /* recordings the other earbud deleted unsynced (STORAGE_LOST) */
    /* primary: recording state as last sent */
    uint32_t sent_ms, sent_id;
    uint16_t sent_segment;
    uint8_t sent_state;
    uint8_t sent_done;         /* rec.auto_done as the other earbud knows it */
    uint8_t flush;             /* ohacp_dev_tws_prepare: send without packing */
    uint32_t flush_ms;
    /* the recording as the other earbud (or this one, before the switch) left it */
    uint8_t known;             /* the fields below were set since the link came up */
    uint8_t cap;               /* it was being captured */
    uint8_t exact;             /* seq is final: that earbud has stopped capturing */
    uint8_t tell_exact;        /* the same, as told to the other earbud after the switch */
    uint8_t access;
    uint32_t seq[OHACP_DEV_TRACKS]; /* next frame of each track */
    uint32_t start_utc_s;
    uint32_t at_ms;            /* when that was */
    uint8_t resume;            /* now primary: goes on when call audio is here */
    uint32_t resume_ms;
#if OHACP_DEV_SPOOL
    /* what a client (its binding slot) acknowledged and deleted of recordings the other earbud may
     * have a part of */
    uint8_t ack_slot, ack_len;
    uint8_t ack[OHACP_DEV_TWS_ACK_MAX];
    uint8_t ndel;
    uint8_t del_slot[OHACP_DEV_TWS_DEL_MAX];
    uint32_t del[OHACP_DEV_TWS_DEL_MAX];
#endif
} ohacp_dev_tws_t;

#endif /* OHACP_DEV_TWS_H */
