/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* A pair of emulated earbuds for tests that work on the device core directly: bound, with a client that
 * has a session (without messages of its own). */
#ifndef PERIPH_TEST_RIG_H
#define PERIPH_TEST_RIG_H

#include "ohacp_dev_priv.h"
#include "periph_pair.h"

#define RIG_NUMBER "+17805550123" /* fictitious; must never be seen in a packet or on the console */

extern periph_pair_t rig_pair;
extern uint32_t rig_now;
extern uint8_t rig_plain_seen; /* it was */

ohacp_dev_t *rig_dev(unsigned i);
/* Two new earbuds; flash_kib 0: no offline recording. */
void rig_setup(uint32_t flash_kib);
void rig_run(uint32_t ms);
void rig_cmd(const char *line);
/* START_RECORDING on the left earbud by the client; the end of it, with everything sent. */
void rig_record(uint8_t retention);
void rig_stop(void);
/* The left earbud restarts on its flash and settings. */
void rig_restart(void);

#endif /* PERIPH_TEST_RIG_H */
