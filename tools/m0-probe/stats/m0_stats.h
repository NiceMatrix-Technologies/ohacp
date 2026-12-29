/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * M0 probe statistics (docs/m0 T1), shared by the phone test apps (live display and verdict)
 * and kept identical to analyze/m0_probe_analyze.py, which stays the reference for results.
 * Phone-side tool code (not firmware): uses double. Fed one packet at a time; memory is bounded
 * by M0_STATS_MAX_S one-second windows.
 */
#ifndef M0_STATS_H
#define M0_STATS_H

#include <stdint.h>

#define M0_STATS_MAX_S 3600u /* longest run summarised (one hour) */

/* Reasons a fixed-rate run fails T1 (bit mask). */
#define M0_FAIL_LOST       0x01u /* packets lost or reordered */
#define M0_FAIL_DISCONNECT 0x02u
#define M0_FAIL_BACKLOG    0x04u /* backlog keeps growing */
#define M0_FAIL_MEDIAN     0x08u /* median below the set rate */

typedef struct {
    uint32_t packets, disconnects, lost, out_of_order;
    double seconds;
    double kbps_p5, kbps_p50, kbps_min;
    double last_kbps;      /* the last complete second (live display) */
    double max_pause_ms;
    uint32_t backlog_max;
    int32_t backlog_growth; /* mean of the last tenth of seconds minus the first tenth, bytes */
} m0_summary_t;

typedef struct {
    uint32_t packets, disconnects, lost, out_of_order;
    double t0, last_t, max_pause;
    uint32_t last_seq;
    uint32_t backlog_max;
    uint32_t nsec;                          /* windows touched so far */
    uint32_t bytes[M0_STATS_MAX_S];         /* payload bytes per second since the first packet */
    uint64_t backlog_sum[M0_STATS_MAX_S];   /* per second: sum and count of the backlog field */
    uint32_t backlog_n[M0_STATS_MAX_S];
} m0_stats_t;

void m0_stats_init(m0_stats_t *s);
/* One probe packet: rx_ms on the phone's monotonic clock, header fields, packet length. */
void m0_stats_packet(m0_stats_t *s, double rx_ms, uint32_t seq, uint32_t backlog, uint32_t len);
void m0_stats_disconnect(m0_stats_t *s);
void m0_stats_summary(const m0_stats_t *s, m0_summary_t *out);
/* T1 verdict of a fixed-rate run: 0 = pass, otherwise M0_FAIL_* bits. */
uint32_t m0_stats_judge(const m0_summary_t *s, double rate_kbps, uint32_t backlog_tolerance);

#endif /* M0_STATS_H */
