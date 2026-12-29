/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks, failures;

void ohacp_test_check(int ok, const char *expr, const char *file, int line)
{
    checks++;
    if (!ok) {
        failures++;
        printf("%s:%d: FAILED: %s\n", file, line, expr);
    }
}

uint32_t ohacp_test_clock(uint32_t start)
{
    const char *s = getenv("OHACP_TEST_CLOCK");
    return s != NULL ? (uint32_t)strtoul(s, NULL, 0) : start;
}

static void dump(const char *label, const uint8_t *p, size_t n)
{
    size_t i;
    printf("  %s (%u):", label, (unsigned)n);
    for (i = 0; i < n; i++) {
        printf(" %02x", p[i]);
    }
    printf("\n");
}

void ohacp_test_check_mem(const void *got, size_t got_len, const void *want, size_t want_len,
                          const char *expr, const char *file, int line)
{
    int ok = got_len == want_len && (want_len == 0u || memcmp(got, want, want_len) == 0);
    ohacp_test_check(ok, expr, file, line);
    if (!ok) {
        dump("got ", (const uint8_t *)got, got_len);
        dump("want", (const uint8_t *)want, want_len);
    }
}

static int nibble(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

size_t ohacp_test_hex(const char *hex, uint8_t *out, size_t cap)
{
    size_t n = 0;
    while (*hex != '\0') {
        int hi, lo;
        if (*hex == ' ') {
            hex++;
            continue;
        }
        hi = nibble(hex[0]);
        lo = hex[1] != '\0' ? nibble(hex[1]) : -1;
        if (hi < 0 || lo < 0 || n >= cap) {
            printf("bad hex literal or buffer too small\n");
            exit(2);
        }
        out[n++] = (uint8_t)((hi << 4) | lo);
        hex += 2;
    }
    return n;
}

int ohacp_test_failures(void)
{
    return (int)failures;
}

int ohacp_test_report(const char *suite)
{
    printf("%s: %u checks, %u failed\n", suite, checks, failures);
    return failures == 0u ? 0 : 1;
}
