/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "m0_stats.h"

#include <stdlib.h>
#include <string.h>

void m0_stats_init(m0_stats_t *s)
{
    memset(s, 0, sizeof *s);
}

void m0_stats_packet(m0_stats_t *s, double rx_ms, uint32_t seq, uint32_t backlog, uint32_t len)
{
    uint32_t w;
    if (s->packets == 0u) {
        s->t0 = rx_ms;
    } else {
        if (rx_ms - s->last_t > s->max_pause) {
            s->max_pause = rx_ms - s->last_t;
        }
        if (seq <= s->last_seq) {
            s->out_of_order++;
        } else if (seq != s->last_seq + 1u) {
            s->lost += seq - s->last_seq - 1u;
        }
    }
    s->last_t = rx_ms;
    s->last_seq = seq;
    s->packets++;
    if (backlog > s->backlog_max) {
        s->backlog_max = backlog;
    }
    w = (uint32_t)((rx_ms - s->t0) / 1000.0);
    if (w < M0_STATS_MAX_S) {
        s->bytes[w] += len;
        s->backlog_sum[w] += backlog;
        s->backlog_n[w]++;
        if (w + 1u > s->nsec) {
            s->nsec = w + 1u;
        }
    }
}

void m0_stats_disconnect(m0_stats_t *s)
{
    s->disconnects++;
}

static int cmp(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return x < y ? -1 : x > y ? 1 : 0;
}

/* Same interpolation as the script's percentile(). */
static double percentile(const double *sorted, uint32_t n, double p)
{
    double k, lo_v;
    uint32_t lo, hi;
    if (n == 0u) {
        return 0.0;
    }
    k = (double)(n - 1u) * p / 100.0;
    lo = (uint32_t)k;
    hi = lo + 1u < n ? lo + 1u : n - 1u;
    lo_v = sorted[lo];
    return lo_v + (sorted[hi] - lo_v) * (k - (double)lo);
}

/* Mean backlog over the seconds [from, to) that saw packets. */
static double backlog_mean(const m0_stats_t *s, uint32_t from, uint32_t to)
{
    double sum = 0.0;
    uint32_t i, n = 0;
    for (i = from; i < to; i++) {
        if (s->backlog_n[i] > 0u) {
            sum += (double)s->backlog_sum[i] / (double)s->backlog_n[i];
            n++;
        }
    }
    return n > 0u ? sum / (double)n : 0.0;
}

void m0_stats_summary(const m0_stats_t *s, m0_summary_t *out)
{
    static double kbps[M0_STATS_MAX_S];
    uint32_t i, last, n = 0, tenth;
    memset(out, 0, sizeof *out);
    out->packets = s->packets;
    out->disconnects = s->disconnects;
    if (s->packets < 2u) {
        return;
    }
    out->lost = s->lost;
    out->out_of_order = s->out_of_order;
    out->seconds = (s->last_t - s->t0) / 1000.0;
    out->max_pause_ms = s->max_pause;
    out->backlog_max = s->backlog_max;
    /* complete seconds only: [1, floor(duration)) like the script */
    last = (uint32_t)((s->last_t - s->t0) / 1000.0);
    if (last > M0_STATS_MAX_S) {
        last = M0_STATS_MAX_S;
    }
    for (i = 1u; i < last; i++) {
        kbps[n++] = (double)s->bytes[i] * 8.0 / 1000.0;
    }
    out->last_kbps = n > 0u ? kbps[n - 1u] : 0.0;
    qsort(kbps, n, sizeof kbps[0], cmp);
    out->kbps_p5 = percentile(kbps, n, 5.0);
    out->kbps_p50 = percentile(kbps, n, 50.0);
    out->kbps_min = n > 0u ? kbps[0] : 0.0;
    tenth = s->nsec / 10u > 0u ? s->nsec / 10u : 1u;
    out->backlog_growth =
        (int32_t)(backlog_mean(s, s->nsec - tenth, s->nsec) - backlog_mean(s, 0, tenth));
}

uint32_t m0_stats_judge(const m0_summary_t *s, double rate_kbps, uint32_t backlog_tolerance)
{
    uint32_t r = 0;
    if (s->lost > 0u || s->out_of_order > 0u) {
        r |= M0_FAIL_LOST;
    }
    if (s->disconnects > 0u) {
        r |= M0_FAIL_DISCONNECT;
    }
    if (s->backlog_growth > (int32_t)backlog_tolerance) {
        r |= M0_FAIL_BACKLOG;
    }
    if (s->kbps_p50 < rate_kbps * 0.95) {
        r |= M0_FAIL_MEDIAN;
    }
    return r;
}
