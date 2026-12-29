/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* M0 probe against a simulated BLE stack (a notification budget per tick) and a RAM Flash:
 * fixed-rate pacing and backlog, best-effort upper bound, stalls, commands, Flash test. */
#include <string.h>

#include "m0_probe.h"
#include "ohacp_test.h"

typedef struct {
    uint64_t now;
    unsigned budget;          /* notifications the stack accepts until the next tick */
    uint32_t got_bytes, got_pkts, last_seq;
    int seq_ok;
    uint8_t flash[4 * 1024];
    unsigned erases, progs, bad_prog;
    int gpio;
} sim_t;

static int sim_notify(void *u, const uint8_t *d, size_t n)
{
    sim_t *s = u;
    uint32_t seq = (uint32_t)d[0] | (uint32_t)d[1] << 8 | (uint32_t)d[2] << 16 | (uint32_t)d[3] << 24;
    if (s->budget == 0u) {
        return 1;
    }
    s->budget--;
    s->seq_ok = s->seq_ok && (s->got_pkts == 0u || seq == s->last_seq + 1u);
    s->last_seq = seq;
    s->got_pkts++;
    s->got_bytes += (uint32_t)n;
    return 0;
}

static uint64_t sim_now(void *u) { return ((sim_t *)u)->now; }

static int sim_erase(void *u, uint32_t sector)
{
    sim_t *s = u;
    memset(s->flash + sector * 1024u, 0xFF, 1024u);
    s->erases++;
    s->now += 30000; /* an erase takes 30 ms */
    return 0;
}

static int sim_prog(void *u, uint32_t addr, const uint8_t *d, size_t n)
{
    sim_t *s = u;
    size_t i;
    for (i = 0; i < n; i++) {
        s->bad_prog += s->flash[addr + i] != 0xFFu; /* programming over unerased bytes */
        s->flash[addr + i] &= d[i];
    }
    s->progs++;
    s->now += 700;
    return 0;
}

static void sim_gpio(void *u, int level) { ((sim_t *)u)->gpio = level; }

static void setup(m0_probe_t *p, sim_t *s)
{
    m0_probe_port_t port = {sim_notify, sim_now, sim_erase, sim_prog, 4, 1024, 256, sim_gpio, NULL};
    memset(s, 0, sizeof *s);
    memset(s->flash, 0, sizeof s->flash); /* not erased */
    s->seq_ok = 1;
    port.user = s;
    m0_probe_init(p, &port);
    m0_probe_connected(p, 247);
}

/* Runs ms milliseconds in 1 ms ticks; the stack accepts per_tick notifications per tick. */
static void run(m0_probe_t *p, sim_t *s, unsigned ms, unsigned per_tick)
{
    unsigned i;
    for (i = 0; i < ms; i++) {
        s->now += 1000;
        s->budget = per_tick;
        m0_probe_poll(p);
    }
}

static void test_fixed_rate(void)
{
    static m0_probe_t p;
    sim_t s;
    const uint8_t start[8] = {M0_PROBE_OP_START, M0_PROBE_MODE_FIXED_RATE, 64, 0, 0, 0, 0, 0};
    uint8_t stat[M0_PROBE_STAT_LEN];
    setup(&p, &s);
    CHECK(m0_probe_ctrl(&p, start, sizeof start) == 0);
    run(&p, &s, 10000, 4); /* 10 s at 64 kbit/s with plenty of room */
    CHECK(s.got_bytes > 79000u && s.got_bytes <= 80000u);
    CHECK(s.seq_ok && p.st.max_backlog < 2u * 244u);

    /* The stack stalls for 300 ms: backlog grows, then drains. The stall is measured from the
     * first refused packet (one is due every ~30 ms at 64 kbit/s) to the next acceptance. */
    run(&p, &s, 300, 0);
    CHECK(p.st.backlog > 2300u && p.st.rejects > 0u);
    run(&p, &s, 1000, 4);
    CHECK(p.st.backlog < 244u && p.st.max_block_us > 268000u && p.st.max_block_us <= 300000u);

    m0_probe_stats(&p, stat);
    CHECK(stat[0] == (uint8_t)p.st.packets && stat[12] == (uint8_t)p.st.max_block_us);
}

static void test_best_effort_and_limits(void)
{
    static m0_probe_t p;
    sim_t s;
    const uint8_t start[8] = {M0_PROBE_OP_START, M0_PROBE_MODE_BEST_EFFORT, 0, 0, 100, 0, 2, 0};
    const uint8_t bad_rate[8] = {M0_PROBE_OP_START, M0_PROBE_MODE_FIXED_RATE, 0, 0, 0, 0, 0, 0};
    setup(&p, &s);
    CHECK(m0_probe_ctrl(&p, bad_rate, sizeof bad_rate) == -1);
    CHECK(m0_probe_ctrl(&p, start, 3) == -1);
    CHECK(m0_probe_ctrl(&p, (const uint8_t *)"\x7f", 1) == -1);
    CHECK(m0_probe_ctrl(&p, start, sizeof start) == 0); /* 100-byte packets, 2 s */
    run(&p, &s, 3000, 2);
    /* 2 per tick until the run ends at 2 s (the tick at exactly 2 s sends nothing) */
    CHECK(s.got_pkts == 3998u && s.got_bytes == 399800u);
    m0_probe_disconnected(&p);
    CHECK(!p.running);
}

static void test_flash(void)
{
    static m0_probe_t p;
    sim_t s;
    const uint8_t pre[4] = {M0_PROBE_OP_FLASH_START, M0_PROBE_FLASH_PREERASED, 64, 0};
    const uint8_t go[4] = {M0_PROBE_OP_FLASH_START, M0_PROBE_FLASH_ERASE_AS_YOU_GO, 64, 0};
    setup(&p, &s);
    CHECK(m0_probe_ctrl(&p, pre, sizeof pre) == 0);
    run(&p, &s, 4, 0); /* 4 sectors erased one per poll */
    CHECK(s.erases == 4u && s.progs == 0u);
    run(&p, &s, 400, 0); /* 64 kbit/s = 8000 B/s: 3200 B in 400 ms */
    CHECK(s.erases == 4u && s.progs >= 11u && s.progs <= 13u && s.bad_prog == 0u);
    CHECK(p.st.max_erase_us == 30000u && p.st.max_prog_us == 700u && s.gpio == 0);
    run(&p, &s, 1000, 0); /* wraps: erases as it goes, never programs unerased bytes */
    CHECK(s.erases > 4u && s.bad_prog == 0u);

    setup(&p, &s);
    CHECK(m0_probe_ctrl(&p, go, sizeof go) == 0);
    run(&p, &s, 200, 0);
    CHECK(s.erases >= 1u && s.bad_prog == 0u);
    p.port.flash_erase = NULL;
    CHECK(m0_probe_ctrl(&p, go, sizeof go) == -1);
}

int main(void)
{
    test_fixed_rate();
    test_best_effort_and_limits();
    test_flash();
    return ohacp_test_report("m0_probe");
}
