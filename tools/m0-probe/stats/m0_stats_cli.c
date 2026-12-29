/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* m0-stats: the C statistics over a probe CSV, printed like `m0_probe_analyze.py --json`, so the
 * test can check both give the same results. Usage: m0-stats run.csv */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "m0_stats.h"

static m0_stats_t st;

int main(int argc, char **argv)
{
    char line[256];
    m0_summary_t s;
    FILE *f;
    if (argc < 2 || (f = fopen(argv[1], "r")) == NULL) {
        fprintf(stderr, "usage: m0-stats run.csv\n");
        return 2;
    }
    m0_stats_init(&st);
    while (fgets(line, sizeof line, f) != NULL) {
        double rx;
        unsigned long seq, dev, len, backlog;
        if (line[0] == '#' || strncmp(line, "rx_ms", 5) == 0) {
            continue;
        }
        if (strstr(line, "disconnect") != NULL) {
            m0_stats_disconnect(&st);
        } else if (sscanf(line, "%lf,%lu,%lu,%lu,%lu", &rx, &seq, &dev, &len, &backlog) == 5) {
            m0_stats_packet(&st, rx, (uint32_t)seq, (uint32_t)backlog, (uint32_t)len);
        }
    }
    fclose(f);
    m0_stats_summary(&st, &s);
    printf("{\"packets\": %u, \"disconnects\": %u, \"seconds\": %.1f, \"kbps_p5\": %.1f, "
           "\"kbps_p50\": %.1f, \"kbps_min\": %.1f, \"lost\": %u, \"out_of_order\": %u, "
           "\"max_pause_ms\": %.1f, \"backlog_max\": %u, \"backlog_growth\": %d}\n",
           s.packets, s.disconnects, s.seconds, s.kbps_p5, s.kbps_p50, s.kbps_min, s.lost,
           s.out_of_order, s.max_pause_ms, s.backlog_max, s.backlog_growth);
    return 0;
}
