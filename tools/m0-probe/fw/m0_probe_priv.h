/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Internal interface between the M0 probe files. */
#ifndef M0_PROBE_PRIV_H
#define M0_PROBE_PRIV_H

#include "m0_probe.h"

int m0_probe_flash_start(m0_probe_t *p, uint8_t mode, uint16_t kbps);
void m0_probe_flash_poll(m0_probe_t *p, uint64_t now);

#endif /* M0_PROBE_PRIV_H */
