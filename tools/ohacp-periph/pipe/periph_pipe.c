/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * ohacp-periph-pipe: the emulated earphone on standard input and output, with simulated time. The
 * conformance tests (tools/conformance) drive it without Bluetooth; any other device simulation can
 * take its place by speaking the same lines:
 *
 *   up <ATT MTU>      the phone connected and subscribed to TX
 *   down              the phone disconnected
 *   info              asks for the Info characteristic
 *   rx <hex>          one link packet written to RX
 *   run <ms>          time passes: at most ms, less when the device sends something
 *   cmd <text>        console command (accept, call in, answer, hangup, ... as in ohacp-periph; the build
 *                     with ANC debugging also takes those of pipe_ear.h)
 *   quit
 *
 * Every line is answered with any number of the lines below and then ". <ms that passed>":
 *
 *   tx <hex>          one link packet notified on TX
 *   info <hex>        value of the Info characteristic
 *   drop              the device ended the link
 *   log <text>        console output of the device
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "periph_pair.h"
#if OHACP_CFG_ANC_DEBUG
#include "pipe_ear.h"
#endif

#define STEP_MS 10u
#define PACKET_MAX 512u

typedef struct {
    int paired;
    periph_t one;
    periph_pair_t pair;
    uint32_t start_ms, now_ms;
    uint32_t kbps;      /* TX limit; 0 = none */
    uint32_t bits;      /* TX budget left */
    uint64_t rng;
    int quiet;
} pipe_t;

static pipe_t g; /* large */

static periph_t *ear(void)
{
    return g.paired ? periph_pair_primary(&g.pair) : &g.one;
}

static uint32_t ear_clock(void)
{
    return g.paired ? periph_pair_clock(&g.pair, g.now_ms) : g.now_ms;
}

/* splitmix64: the same seed gives the same run. */
static void pipe_random(void *user, uint8_t *out, size_t n)
{
    (void)user;
    while (n-- > 0u) {
        uint64_t z = (g.rng += 0x9E3779B97F4A7C15u);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9u;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBu;
        *out++ = (uint8_t)(z >> 56);
    }
}

static void pipe_log(void *user, const char *line)
{
    (void)user;
    if (!g.quiet) {
        printf("log %s\n", line);
    }
}

static void print_hex(const char *word, const uint8_t *data, size_t n)
{
    size_t i;
    printf("%s ", word);
    for (i = 0; i < n; i++) {
        printf("%02x", (unsigned)data[i]);
    }
    putchar('\n');
}

static size_t parse_hex(const char *text, uint8_t *out, size_t cap)
{
    size_t n = 0;
    unsigned v;
    while (n < cap && sscanf(text, "%2x", &v) == 1) {
        out[n++] = (uint8_t)v;
        text += 2;
    }
    return n;
}

/* Sends what is waiting, within the TX budget. Returns 1 if the device sent something or ended the link. */
static int drain(void)
{
    uint8_t pkt[PACKET_MAX];
    size_t n;
    int any = 0;
    while ((g.kbps == 0u || g.bits > 0u) && (n = periph_tx_next(ear(), pkt, sizeof pkt, ear_clock())) > 0u) {
        print_hex("tx", pkt, n);
        g.bits -= g.bits < (uint32_t)n * 8u ? g.bits : (uint32_t)n * 8u;
        any = 1;
    }
    if (g.paired && g.pair.dropped) {
        g.pair.dropped = 0;
        puts("drop");
        any = 1;
    }
    return any;
}

static uint32_t run(uint32_t ms)
{
    uint32_t passed = 0, step;
    while (passed < ms) {
        step = ms - passed < STEP_MS ? ms - passed : STEP_MS;
        passed += step;
        g.now_ms += step;
        g.bits = g.kbps * STEP_MS; /* no credit for idle time, as on a radio */
        if (g.paired) {
            periph_pair_tick(&g.pair, g.now_ms);
        } else {
            periph_tick(&g.one, g.now_ms);
        }
        if (drain()) {
            break;
        }
    }
    return passed;
}

/* 0 for "quit". */
static int handle(char *line)
{
    char *arg = strchr(line, ' ');
    uint8_t buf[PACKET_MAX];
    uint32_t passed = 0;
    arg = arg != NULL ? (*arg = '\0', arg + 1) : line + strlen(line);
    if (strcmp(line, "quit") == 0) {
        return 0;
    } else if (strcmp(line, "run") == 0) {
        passed = run((uint32_t)strtoul(arg, NULL, 10));
    } else if (strcmp(line, "rx") == 0) {
        size_t n = parse_hex(arg, buf, sizeof buf);
        periph_rx(ear(), buf, n, ear_clock());
    } else if (strcmp(line, "up") == 0) {
        periph_link_up(ear(), (uint16_t)strtoul(arg, NULL, 10), ear_clock());
    } else if (strcmp(line, "down") == 0) {
        periph_link_down(ear(), ear_clock());
    } else if (strcmp(line, "info") == 0) {
        periph_info(ear(), buf);
        print_hex("info", buf, OHACP_INFO_LEN);
#if OHACP_CFG_ANC_DEBUG
    } else if (strcmp(line, "cmd") == 0 && pipe_ear_command(arg)) {
#endif
    } else if (strcmp(line, "cmd") == 0) {
        if (g.paired) {
            (void)periph_pair_command(&g.pair, arg, g.now_ms);
        } else {
            (void)periph_command(&g.one, arg, g.now_ms);
        }
    } else {
        printf("log ? %s\n", line);
    }
    printf(". %lu\n", (unsigned long)passed);
    return fflush(stdout) == 0;
}

int main(int argc, char **argv)
{
    static char line[2u * PACKET_MAX + 16u];
    periph_cfg_t cfg;
    uint32_t spool = 16384, flash = 0, call_kbps = 0;
    int i;
    memset(&cfg, 0, sizeof cfg);
    for (i = 1; i < argc; i++) {
        const char *value = i + 1 < argc ? argv[i + 1] : "0";
        uint32_t *number = strcmp(argv[i], "--spool-bytes") == 0 ? &spool
                         : strcmp(argv[i], "--flash-kib") == 0 ? &flash
                         : strcmp(argv[i], "--call-kbps") == 0 ? &call_kbps
                         : strcmp(argv[i], "--tx-kbps") == 0 ? &g.kbps
                         : strcmp(argv[i], "--clock") == 0 ? &g.start_ms : NULL;
        if (number != NULL) {
            *number = (uint32_t)strtoul(value, NULL, 0);
            i++;
        } else if (strcmp(argv[i], "--seed") == 0) {
            g.rng = strtoull(value, NULL, 0);
            i++;
        } else if (strcmp(argv[i], "--state") == 0) { /* keeps bindings from one run to the next */
            cfg.state_path = value;
            i++;
        } else if (strcmp(argv[i], "--tws") == 0) {
            g.paired = 1;
        } else if (strcmp(argv[i], "--quiet") == 0) {
            g.quiet = 1;
        } else {
            fprintf(stderr, "usage: ohacp-periph-pipe [--spool-bytes N] [--flash-kib N] [--call-kbps N] "
                            "[--tx-kbps N] [--tws] [--clock MS] [--seed N] [--state FILE] [--quiet]\n");
            return 2;
        }
    }
    cfg.spool_bytes = (uint16_t)(spool > 65535u ? 65535u : spool);
    cfg.flash_kib = flash;
    cfg.call_kbps = (uint16_t)call_kbps;
    cfg.random = pipe_random;
    cfg.log = pipe_log;
#if OHACP_CFG_ANC_DEBUG
    cfg.ear = pipe_ear;
#endif
    g.now_ms = g.start_ms;
    if ((g.paired ? periph_pair_init(&g.pair, &cfg, g.now_ms) : periph_init(&g.one, &cfg, g.now_ms)) != 0) {
        fprintf(stderr, "cannot start the device\n");
        return 1;
    }
    while (fgets(line, sizeof line, stdin) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        if (!handle(line)) {
            break;
        }
    }
    if (g.paired) {
        periph_pair_close(&g.pair);
    } else {
        periph_close(&g.one);
    }
    return 0;
}
