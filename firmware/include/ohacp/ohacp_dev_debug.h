/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Device state of ANC debugging (spec 3.13); part of ohacp_dev_t when OHACP_CFG_ANC_DEBUG. */
#ifndef OHACP_DEV_DEBUG_H
#define OHACP_DEV_DEBUG_H

#include <stdint.h>

#include "ohacp/ohacp_dev_noise.h"
#include "ohacp/ohacp_dev_rec.h"
#include "ohacp_config.h"

#if OHACP_CFG_ANC_DEBUG

#if !OHACP_CFG_DEV_MODE
#error "ohacp_config.h: OHACP_CFG_ANC_DEBUG is for development firmware (OHACP_CFG_DEV_MODE=1) only"
#endif
#if !OHACP_DEV_ANC_ENGINE
#error "ohacp_config.h: OHACP_CFG_ANC_DEBUG needs OHACP_CFG_NOISE_CONTROL and OHACP_CFG_ANC_ENGINE"
#endif

#if OHACP_DEV_ARCHIVE && !OHACP_CFG_PCM_INPUT
#error "ohacp_config.h: OHACP_CFG_ANC_DEBUG with offline recording needs OHACP_CFG_PCM_INPUT"
#endif

#include "ohacp/ohacp_msg_anc.h"
#include "ohacp/ohacp_sweep.h"

/* ANC_MEASURE keeps its recording on flash. */
#define OHACP_DEV_ANC_MEASURE OHACP_DEV_ARCHIVE
#define OHACP_DEV_MEASURE_SPF (OHACP_CFG_ENC_FRAME_MAX / 2u) /* samples of the longest PCM frame */

#if OHACP_CFG_ANC_MEASURE_FRAMES != 2 && OHACP_CFG_ANC_MEASURE_FRAMES != 4 && \
    OHACP_CFG_ANC_MEASURE_FRAMES != 8 && OHACP_CFG_ANC_MEASURE_FRAMES != 16
#error "ohacp_config.h: OHACP_CFG_ANC_MEASURE_FRAMES must be 2, 4, 8 or 16"
#endif

/* One 10 ms frame on its way from the low-latency path to ohacp_dev_poll(). */
typedef struct {
    uint32_t lost;                               /* frames lost right before this one */
    int16_t mic[2][OHACP_DEV_MEASURE_SPF];       /* reference, error */
} ohacp_dev_mframe_t;

typedef struct {
#if OHACP_DEV_ANC_MEASURE
    /* BLE task */
    uint8_t on;                /* the running recording is a measurement */
    uint8_t keep;              /* KEEP_LISTENING */
    uint8_t binding;           /* slot of the binding that asked for it */
    uint32_t id;
    uint32_t seen_ms;          /* the path last delivered a frame */
    volatile uint8_t rd;       /* frames taken from q */
    /* low-latency path, while run is set */
    volatile uint8_t run;      /* set by the BLE task; the path clears it after the last frame */
    volatile uint8_t wr;       /* frames put into q */
    uint8_t started;           /* the noise cancellation has faded out */
    uint8_t skip;              /* no room for the frame being captured */
    uint16_t spf, k;
    uint32_t frames_left;
    uint32_t sound_left;       /* samples of the stimulus still to play */
    uint32_t lost;
    ohacp_sweep_t sweep;
    ohacp_dev_mframe_t q[OHACP_CFG_ANC_MEASURE_FRAMES];
#endif
    /* ANC_LOAD (BLE task) */
    uint8_t block[OHACP_ANC_LOAD_MAX];
    uint16_t have, total;      /* received so far, of */
    uint8_t listen, level;     /* what the loaded parameters replace; 0: nothing loaded */
    uint8_t cur;               /* slot in use */
    ohacp_anc_params_t slot[2];
} ohacp_dev_debug_t;

#else
#define OHACP_DEV_ANC_MEASURE 0
#endif

#endif /* OHACP_DEV_DEBUG_H */
