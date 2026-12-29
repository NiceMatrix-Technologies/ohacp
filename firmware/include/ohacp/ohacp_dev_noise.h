/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Device state of noise control (spec 3.10); part of ohacp_dev_t when OHACP_CFG_NOISE_CONTROL. */
#ifndef OHACP_DEV_NOISE_H
#define OHACP_DEV_NOISE_H

#include <stdint.h>

#include "ohacp/ohacp_msg_noise.h"
#include "ohacp_config.h"

#define OHACP_DEV_NR_UPLINK  (OHACP_CFG_NOISE_CONTROL && OHACP_CFG_NR_UPLINK)
#define OHACP_DEV_ANC_ENGINE (OHACP_CFG_NOISE_CONTROL && OHACP_CFG_ANC_ENGINE)

#if OHACP_DEV_NR_UPLINK
#include "ohacp/ohacp_nr.h"
#endif
#if OHACP_DEV_ANC_ENGINE
#include "ohacp/ohacp_anc.h"
#endif

typedef struct {
    ohacp_noise_state_t st;         /* setting in effect and protection flags */
    volatile uint8_t pending;       /* NOISE_STATE to send from ohacp_dev_poll (audio task set it) */
#if OHACP_DEV_NR_UPLINK
    ohacp_nr_t nr;
    uint32_t nr_rate;               /* rate of the instance running in this call; 0 = none */
    uint8_t in_call;                /* uplink blocks seen in this call: too late to start */
    volatile uint8_t call_ended;    /* set when the call ends: the next call starts fresh */
#endif
#if OHACP_DEV_ANC_ENGINE
    ohacp_anc_t anc;
    uint8_t anc_stop_seen;          /* the engine's protection stop was reported */
#endif
} ohacp_dev_noise_t;

#endif /* OHACP_DEV_NOISE_H */
