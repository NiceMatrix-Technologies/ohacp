/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Fuzz target: a stream of link packets into both reassembler roles. */
#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_link.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static uint8_t b[3][96];
    ohacp_reasm_slot_t slots[3];
    ohacp_reasm_t dev, cli;
    ohacp_msg_view_t v;
    size_t pos = 0;
    unsigned i;

    for (i = 0; i < 3; i++) {
        slots[i].buf = b[i];
        slots[i].cap = (uint16_t)(sizeof b[i] - 16u * i);
    }
    ohacp_reasm_init(&dev, OHACP_REASM_FROM_CLIENT, slots, 2);
    ohacp_reasm_init(&cli, OHACP_REASM_FROM_DEVICE, slots + 2, 1);

    /* Each packet: one length byte (0..31) followed by that many bytes. */
    while (pos < size) {
        size_t n = data[pos++] & 0x1Fu;
        if (n > size - pos) {
            n = size - pos;
        }
        if (ohacp_reasm_push(&dev, data + pos, n, &v) == OHACP_REASM_COMPLETE) {
            volatile uint8_t sink = v.len ? v.data[v.len - 1u] : 0u;
            (void)sink;
        }
        if (ohacp_reasm_push(&cli, data + pos, n, &v) == OHACP_REASM_COMPLETE) {
            volatile uint8_t sink = v.len ? v.data[0] : 0u;
            (void)sink;
        }
        pos += n;
    }
    return 0;
}
