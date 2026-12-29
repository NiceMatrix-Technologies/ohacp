/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Minimal test harness shared by all C unit tests (no third-party framework). */
#ifndef OHACP_TEST_H
#define OHACP_TEST_H

#include <stddef.h>
#include <stdint.h>

void ohacp_test_check(int ok, const char *expr, const char *file, int line);
void ohacp_test_check_mem(const void *got, size_t got_len, const void *want, size_t want_len,
                          const char *expr, const char *file, int line);
/* Parses "01 ab ..." (spaces optional) into out; returns the byte count (aborts on bad input). */
size_t ohacp_test_hex(const char *hex, uint8_t *out, size_t cap);
/* Value the simulated millisecond clock starts at: `start`, or the environment variable
 * OHACP_TEST_CLOCK, with which CTest repeats time-dependent tests across 2^31 and 2^32 ms. */
uint32_t ohacp_test_clock(uint32_t start);
/* Failed checks so far. */
int ohacp_test_failures(void);
/* Prints a summary and returns the process exit code. */
int ohacp_test_report(const char *suite);

#define CHECK(c) ohacp_test_check((c) ? 1 : 0, #c, __FILE__, __LINE__)
#define CHECK_MEM(got, got_len, want, want_len) \
    ohacp_test_check_mem((got), (got_len), (want), (want_len), #got, __FILE__, __LINE__)

#endif /* OHACP_TEST_H */
