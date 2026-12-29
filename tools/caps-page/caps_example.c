/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Example ohacp_caps_fill() for ohacp-caps-page: a low-end earphone that forwards its call
 * codec's frames (mSBC, CVSD) on two tracks. */
#include <string.h>

#include "ohacp/ohacp_msg_caps.h"
#include "ohacp/ohacp_registry.h"

void ohacp_caps_fill(ohacp_caps_t *c);

void ohacp_caps_fill(ohacp_caps_t *c)
{
    ohacp_caps_init(c);
    strcpy(c->brand, "Example");
    strcpy(c->model, "EXAMPLE-NANO");
    strcpy(c->fw_version, "1.0.0");
    c->ncodecs = 2;
    c->codecs[0] = (ohacp_codec_cap_t){OHACP_CODEC_MSBC, 1u << OHACP_RATE_16000,
                                       (1u << OHACP_LAYOUT_UPLINK) | (1u << OHACP_LAYOUT_DUAL),
                                       1u << OHACP_DUR_7_5MS, 0, 0, OHACP_CODEC_FLAG_PASSTHROUGH};
    c->codecs[1] = (ohacp_codec_cap_t){OHACP_CODEC_CVSD, 1u << OHACP_RATE_8000,
                                       (1u << OHACP_LAYOUT_UPLINK) | (1u << OHACP_LAYOUT_DUAL),
                                       1u << OHACP_DUR_7_5MS, 0, 0, OHACP_CODEC_FLAG_PASSTHROUGH};
    c->bind_slots = 2;
}
