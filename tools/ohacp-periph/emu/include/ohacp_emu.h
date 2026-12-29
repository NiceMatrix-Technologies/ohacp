/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Test-only: the earphone emulator core (tools/ohacp-periph) behind an opaque handle, so the App
 * SDK tests (Swift, and Kotlin through JNI) run a real device in-process without seeing firmware
 * headers. Bindings are kept in
 * memory; random bytes come from the system.
 */
#ifndef OHACP_EMU_H
#define OHACP_EMU_H

#include <stddef.h>
#include <stdint.h>

typedef struct ohacp_emu ohacp_emu_t;

ohacp_emu_t *ohacp_emu_create(uint16_t spool_bytes, uint32_t now_ms);
/* With a simulated flash of flash_kib KiB (offline recording, capture policy), kept in memory. */
ohacp_emu_t *ohacp_emu_create_flash(uint16_t spool_bytes, uint32_t flash_kib, uint32_t now_ms);
/* Two earbuds as one earphone (spec 5.8): the functions below then act on the current primary, and
 * the commands "switch [ms]", "lose [ms]" and "return" change roles. */
ohacp_emu_t *ohacp_emu_create_pair(uint16_t spool_bytes, uint32_t flash_kib, uint32_t now_ms);
/* 1 once after a role switch ended the link: the transport reports a disconnection. */
int ohacp_emu_dropped(ohacp_emu_t *e);
void ohacp_emu_destroy(ohacp_emu_t *e);
/* Info characteristic value; returns its length (16). */
size_t ohacp_emu_info(const ohacp_emu_t *e, uint8_t *out, size_t cap);
void ohacp_emu_link_up(ohacp_emu_t *e, uint16_t att_mtu, uint32_t now_ms);
void ohacp_emu_link_down(ohacp_emu_t *e, uint32_t now_ms);
void ohacp_emu_rx(ohacp_emu_t *e, const uint8_t *pkt, size_t len, uint32_t now_ms);
size_t ohacp_emu_tx_next(ohacp_emu_t *e, uint8_t *out, size_t cap, uint32_t now_ms);
void ohacp_emu_tick(ohacp_emu_t *e, uint32_t now_ms);
/* Console command ("accept", "call in", "answer", "hangup", "stall 500", ...). */
void ohacp_emu_command(ohacp_emu_t *e, const char *line, uint32_t now_ms);
/* Frames captured so far on a track (sequence numbers 0 ..< result; a pair: the last one + 1). */
uint32_t ohacp_emu_captured(const ohacp_emu_t *e, uint8_t track);

#endif /* OHACP_EMU_H */
