/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Runs a libFuzzer-style target on deterministic pseudo-random inputs, so fuzz targets are
 * exercised in every build (including compilers without libFuzzer). Usage: <prog> [iterations]
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int main(int argc, char **argv)
{
    static uint8_t buf[512];
    unsigned long iterations = argc > 1 ? strtoul(argv[1], NULL, 10) : 200000ul;
    uint32_t x = 0x12345678u;
    unsigned long it;
    size_t i, len;
    for (it = 0; it < iterations; it++) {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        len = (size_t)(x % sizeof buf);
        for (i = 0; i < len; i++) {
            x ^= x << 13;
            x ^= x >> 17;
            x ^= x << 5;
            /* Bias towards small values and protocol-like bytes. */
            buf[i] = (uint8_t)((x & 0x100u) ? (x & 0x0Fu) : (x >> 24));
        }
        LLVMFuzzerTestOneInput(buf, len);
    }
    printf("fuzz standalone: %lu inputs\n", iterations);
    return 0;
}
