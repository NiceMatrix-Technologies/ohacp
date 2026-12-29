/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "rig.h"

#include <string.h>

#include "ohacp/ohacp_registry.h"
#include "ohacp_test.h"

periph_pair_t rig_pair;
uint32_t rig_now;
static uint32_t rng = 7u;
uint8_t rig_plain_seen;

static void rnd(void *user, uint8_t *out, size_t n)
{
    (void)user;
    while (n-- > 0u) {
        rng = rng * 1664525u + 1013904223u;
        *out++ = (uint8_t)(rng >> 24);
    }
}

static void quiet(void *user, const char *line)
{
    (void)user;
    CHECK(strstr(line, &RIG_NUMBER[2]) == NULL); /* not in a log either */
}

ohacp_dev_t *rig_dev(unsigned i)
{
    return &rig_pair.ear[i].dev;
}

void rig_run(uint32_t ms)
{
    uint8_t pkt[600];
    uint32_t t;
    size_t n, i;
    for (t = 0; t < ms; t += 10u) {
        rig_now += 10u;
        periph_pair_tick(&rig_pair, rig_now);
        while ((n = periph_tx_next(periph_pair_primary(&rig_pair), pkt, sizeof pkt, periph_pair_clock(&rig_pair, rig_now))) > 0u) {
            for (i = 0; i + 10u <= n; i++) {
                rig_plain_seen |= (uint8_t)(memcmp(pkt + i, &RIG_NUMBER[2], 10) == 0);
            }
        }
    }
}

void rig_cmd(const char *line)
{
    (void)periph_pair_command(&rig_pair, line, rig_now);
}

/* A rig_pair with a binding that may read recordings, and a session of it. */
void rig_setup(uint32_t flash_kib)
{
    periph_cfg_t cfg;
    unsigned i;
    memset(&cfg, 0, sizeof cfg);
    cfg.spool_bytes = OHACP_DEV_SPOOL ? 32768u : 0u;
    cfg.flash_kib = flash_kib;
    cfg.random = rnd;
    cfg.log = quiet;
    rig_now = rig_now == 0u ? ohacp_test_clock(5000) : rig_now;
    periph_pair_close(&rig_pair);
    CHECK(periph_pair_init(&rig_pair, &cfg, rig_now) == 0);
    for (i = 0; i < 2u; i++) {
        rig_dev(i)->bindings[0].used = 1;
        rig_dev(i)->bindings[0].binding_id = 1;
        rig_dev(i)->bindings[0].permissions = OHACP_PERM_RECORD | OHACP_PERM_STORAGE;
    }
    periph_link_up(&rig_pair.ear[0], 247, rig_now);
    rig_dev(0)->sessions[0].id = 1;
    rig_dev(0)->sessions[0].permissions = OHACP_PERM_RECORD | OHACP_PERM_STORAGE;
    rig_dev(0)->sessions[0].slot = 0;
    rig_run(100);
}

void rig_record(uint8_t retention)
{
    ohacp_start_req_t q;
    int chosen;
    memset(&q, 0, sizeof q);
    q.retention = retention;
    q.count = 1;
    q.prefs[0].layout = OHACP_LAYOUT_DUAL;
    q.prefs[0].codec = OHACP_CODEC_IMA_ADPCM;
    q.prefs[0].rate = OHACP_RATE_8000;
    q.prefs[0].duration = OHACP_DUR_20MS;
    CHECK(ohacp_dev_rec_admit(rig_dev(0), retention) == OHACP_ST_OK);
    chosen = ohacp_dev_rec_open(rig_dev(0), &q, 1);
    CHECK(chosen == 0);
    ohacp_dev_rec_first_segment(rig_dev(0), chosen);
}

void rig_stop(void)
{
    ohacp_dev_rec_finish(rig_dev(0), OHACP_SEGEND_RECORDING_STOP, OHACP_RECREASON_CLIENT, NULL);
    rig_run(3000); /* what was captured is sent */
}

void rig_restart(void)
{
    periph_t *p = &rig_pair.ear[0];
    ohacp_dev_binding_t b = rig_dev(0)->bindings[0];
    memcpy(p->bindings[0], "\x01\x01\x03\x00", 4); /* the binding as the store keeps it */
    memcpy(p->bindings[0] + 4, b.key, sizeof b.key);
    p->bound[0] = 1;
    CHECK(periph_core_init(p) == 0);
}
