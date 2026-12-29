/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Link cost of a stream configuration (spec 2.9): ATT payload throughput and link packet rate
 * when every live message packs as many frames as fit in 100 ms (at most 16 frames and
 * OHACP_DEV_TX_MAX bytes). Shared by the firmware (feasibility, downgrade) and the phone host
 * (choosing a start configuration and upgrades, ADR-0008). Integer math only.
 */
#ifndef OHACP_BUDGET_H
#define OHACP_BUDGET_H

#include <stdint.h>

#include "ohacp/ohacp_msg_recording.h"

#define OHACP_PACK_WINDOW_US 100000u
#define OHACP_ATT_MTU_MIN    23u

typedef struct {
    uint16_t frame_bytes;    /* per frame, including the u8 length of variable-size codecs */
    uint8_t frames_per_msg;  /* frames in one live message */
    uint16_t msg_bytes;      /* one live message (3-byte header + frames) */
    uint8_t tracks;          /* 2 for DUAL, otherwise 1 */
    uint32_t att_bps;        /* ATT payload bits per second, all tracks, rounded up */
    uint32_t pkts_per_s;     /* link packets per second, all tracks, rounded up */
} ohacp_cost_t;

/*
 * Frame size of a configuration in bytes (variable-size codecs: kbps-derived payload plus the
 * length byte; kbps must be non-zero for them). Returns 0 for invalid or unsupported values.
 */
uint16_t ohacp_frame_bytes(const ohacp_stream_config_t *c);

/*
 * Fills *out for att_mtu (>= 23). Returns OHACP_OK, or OHACP_E_RANGE for an invalid
 * configuration, a frame that does not fit in one message, or an MTU below 23.
 */
int ohacp_stream_cost(const ohacp_stream_config_t *c, uint16_t att_mtu, ohacp_cost_t *out);

/* 1 if cost_bps <= pct % of budget_kbps (budget_kbps in kbit/s). */
int ohacp_cost_within(uint32_t cost_bps, uint16_t budget_kbps, uint8_t pct);

#endif /* OHACP_BUDGET_H */
