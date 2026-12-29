/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Nano profile (ADR-0011): the smallest earphones (a few KiB of free RAM, no flash for audio).
 * Everything the spec requires stays: binding, authentication, encrypted frames, segments,
 * gaps, reconnection. What goes: the retention store (LIVE only), offline recording, the
 * capture policy, stream changes during a recording, time anchors, a second session; the
 * capabilities are generated at build time (tools/caps-page, ohacp_dev_cfg_t.caps_page).
 * Use with -DOHACP_PROFILE_NANO; the chip's AES block is recommended (-DOHACP_AES_EXTERNAL).
 */
#ifndef OHACP_PROFILE_NANO_H
#define OHACP_PROFILE_NANO_H

#define OHACP_CFG_SPOOL_BYTES         0
#define OHACP_CFG_ARCHIVE             0
#define OHACP_CFG_AUTO_CAPTURE        0
#define OHACP_CFG_RATE_ADAPT          0
#define OHACP_CFG_CAPTURE_TIMESTAMPS  0
#define OHACP_CFG_MAX_SESSIONS        1
#define OHACP_CFG_BIND_SLOTS          2
#define OHACP_CFG_AUDIO_RING_BYTES    1536
#define OHACP_CFG_LIVE_MSG_MAX        400
#define OHACP_CFG_CTL_TXQ_BYTES       256
#define OHACP_CFG_ENC_FRAME_MAX       164
#define OHACP_CFG_CAPS_PAGE           1   /* capabilities generated at build time */

#endif /* OHACP_PROFILE_NANO_H */
