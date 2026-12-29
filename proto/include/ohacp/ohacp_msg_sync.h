/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Message bodies for acknowledgement (spec 5.5): ACK_COMMIT with optional ACK_RANGE TLVs. */
#ifndef OHACP_MSG_SYNC_H
#define OHACP_MSG_SYNC_H

#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_msg_recording.h"
#include "ohacp/ohacp_wire.h"

#define OHACP_ACK_RANGES_MAX 8u

typedef struct {
    uint8_t track;
    uint32_t from;
    uint32_t to; /* exclusive */
} ohacp_seq_range_t;

typedef struct {
    uint32_t recording_id;
    uint8_t count;
    uint8_t track[OHACP_TRACKS_MAX];
    uint32_t next_seq[OHACP_TRACKS_MAX];
    uint8_t nranges;
    ohacp_seq_range_t ranges[OHACP_ACK_RANGES_MAX];
} ohacp_ack_commit_t;

/* Ranges beyond OHACP_ACK_RANGES_MAX are ignored by the reader (they are only an optimisation). */
int ohacp_ack_commit_read(const uint8_t *body, size_t len, ohacp_ack_commit_t *out);
void ohacp_ack_commit_write(ohacp_wr_t *w, const ohacp_ack_commit_t *in);

#endif /* OHACP_MSG_SYNC_H */
