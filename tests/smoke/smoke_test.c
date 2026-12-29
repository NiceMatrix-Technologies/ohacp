/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Build-chain smoke test: the public headers compile as strict C99 and the version macros agree. */
#include <stdio.h>

#include "ohacp/ohacp_proto_version.h"

int main(void)
{
    if (OHACP_PROTOCOL_VERSION != 0x0100u) {
        printf("FAIL: protocol version 0x%04x, expected 0x0100\n", (unsigned)OHACP_PROTOCOL_VERSION);
        return 1;
    }
    printf("OK: OHACP protocol %u.%u\n", (unsigned)OHACP_PROTOCOL_VERSION_MAJOR,
           (unsigned)OHACP_PROTOCOL_VERSION_MINOR);
    return 0;
}
