/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Two emulated earbuds: what the vendor firmware does around the device core (see periph_pair.h). */
#include "periph_pair.h"

#include <stdlib.h>
#include <string.h>

#include "ohacp/ohacp_registry.h"

#define LATENCY_MS 20u
#define GAP_MS     150u

static const char *const side[2] = {"left", "right"};

static uint32_t at(const periph_pair_t *p, unsigned i, uint32_t now_ms)
{
    return now_ms + p->skew[i];
}

/* The clock both earbuds read, also outside periph_tick(). */
static void clocks(periph_pair_t *p, uint32_t now_ms)
{
    p->now_ms = now_ms;
    p->ear[0].now_ms = at(p, 0, now_ms);
    p->ear[1].now_ms = at(p, 1, now_ms);
}

int periph_pair_send(void *user, const uint8_t *msg, uint16_t len)
{
    periph_t *from = user;
    periph_pair_t *p = from->pair;
    periph_pair_msg_t *m;
    if (p == NULL || !p->link || p->nqueue == PERIPH_PAIR_QUEUE || len > sizeof p->queue[0].data) {
        return -1;
    }
    if (p->busy > 0u) {
        p->busy--;
        return -1;
    }
    m = &p->queue[p->nqueue++];
    m->to = from == &p->ear[0] ? 1u : 0u;
    m->len = len;
    m->due_ms = p->now_ms + p->latency_ms;
    memcpy(m->data, msg, len);
    p->sent++;
    p->bytes += len;
    p->largest = len > p->largest ? len : p->largest;
    return 0;
}

static void deliver(periph_pair_t *p)
{
    periph_pair_msg_t m;
    while (p->nqueue > 0u && (int32_t)(p->now_ms - p->queue[0].due_ms) >= 0) {
        m = p->queue[0];
        p->nqueue--;
        memmove(p->queue, p->queue + 1, p->nqueue * sizeof p->queue[0]);
        if (!p->off[m.to]) {
            ohacp_dev_tws_receive(&p->ear[m.to].dev, m.data, m.len);
        }
    }
}

void periph_pair_link(periph_pair_t *p, int up, uint32_t now_ms)
{
    unsigned i;
    clocks(p, now_ms);
    p->link = (uint8_t)(up && !p->off[0] && !p->off[1]);
    if (!p->link) {
        p->nqueue = 0; /* what was in the air is lost */
    }
    for (i = 0; i < 2u; i++) {
        if (!p->off[i]) {
            ohacp_dev_tws_link(&p->ear[i].dev, p->link);
        }
    }
}

static int start_ear(periph_pair_t *p, unsigned i)
{
    if (periph_init(&p->ear[i], &p->cfg[i], at(p, i, p->now_ms)) != 0) {
        return -1;
    }
    p->ear[i].pair = p;
    return 0;
}

int periph_pair_init(periph_pair_t *p, const periph_cfg_t *cfg, uint32_t now_ms)
{
    static char state[1024], flash[1024];
    memset(p, 0, sizeof *p);
    p->cfg[0] = *cfg;
    p->cfg[0].component = OHACP_COMPONENT_LEFT;
    p->cfg[1] = p->cfg[0];
    p->cfg[1].component = OHACP_COMPONENT_RIGHT;
    if (cfg->state_path != NULL) {
        (void)snprintf(state, sizeof state, "%s.right", cfg->state_path);
        p->cfg[1].state_path = state;
    }
    if (cfg->flash_path != NULL) {
        (void)snprintf(flash, sizeof flash, "%s.right", cfg->flash_path);
        p->cfg[1].flash_path = flash;
    }
    p->latency_ms = LATENCY_MS;
    p->skew[1] = 0x12345678u;
    p->now_ms = now_ms;
    if (start_ear(p, 0) != 0) {
        return -1;
    }
    p->cfg[1].device_id = p->ear[0].device_id; /* written to both at the factory */
    if (start_ear(p, 1) != 0) {
        return -1;
    }
    ohacp_dev_tws_role(&p->ear[1].dev, OHACP_TWS_SECONDARY);
    periph_pair_link(p, 1, now_ms);
    return 0;
}

void periph_pair_close(periph_pair_t *p)
{
    periph_close(&p->ear[0]);
    periph_close(&p->ear[1]);
}

periph_t *periph_pair_primary(periph_pair_t *p)
{
    return &p->ear[p->primary];
}

uint32_t periph_pair_clock(const periph_pair_t *p, uint32_t now_ms)
{
    return at(p, p->primary, now_ms);
}

/* The phone's link ends, the other earbud takes the role; the call follows after gap_ms. */
static void swap(periph_pair_t *p, int planned)
{
    unsigned old = p->primary, now = 1u - old;
    periph_t *o = &p->ear[old];
    p->preparing = 0;
    if (!p->moving) { /* else the call has not arrived here yet: still on its way */
        p->call_state = o->call_state;
        p->route = o->route;
        p->sco = o->sco;
    }
    if (o->connected) {
        periph_link_down(o, at(p, old, p->now_ms));
        p->dropped = 1;
    }
    if (planned) {
        ohacp_dev_tws_role(&o->dev, OHACP_TWS_SECONDARY);
        periph_set_call(o, OHACP_CALL_IDLE, OHACP_ROUTE_NONE, OHACP_SCO_UNKNOWN);
    }
    p->primary = (uint8_t)now;
    ohacp_dev_tws_role(&p->ear[now].dev, OHACP_TWS_PRIMARY);
    p->moving = p->call_state != OHACP_CALL_IDLE;
    p->moved_ms = p->now_ms;
    periph_logf(&p->ear[now], "* The %s earbud is now the primary", side[now]);
}

void periph_pair_switch(periph_pair_t *p, uint32_t gap_ms, uint32_t now_ms)
{
    clocks(p, now_ms);
    if (!p->link) {
        periph_logf(periph_pair_primary(p), "! The other earbud is not connected");
        return;
    }
    p->gap_ms = gap_ms;
    p->preparing = 1;
}

void periph_pair_lose(periph_pair_t *p, uint32_t gap_ms, uint32_t now_ms)
{
    unsigned old = p->primary;
    clocks(p, now_ms);
    if (p->off[1u - old]) {
        periph_logf(periph_pair_primary(p), "! The other earbud is off");
        return;
    }
    p->gap_ms = gap_ms;
    p->off[old] = 1;
    periph_pair_link(p, 0, now_ms);
    swap(p, 0);
}

void periph_pair_return(periph_pair_t *p, uint32_t now_ms)
{
    unsigned i = 1u - p->primary;
    clocks(p, now_ms);
    if (!p->off[i]) {
        return;
    }
    /* what is stored (bindings, settings, flash) stayed in periph_t; the core's RAM starts empty */
    p->ear[i].call_state = OHACP_CALL_IDLE;
    p->ear[i].route = OHACP_ROUTE_NONE;
    p->ear[i].sco = OHACP_SCO_UNKNOWN;
    (void)periph_core_init(&p->ear[i]);
    p->off[i] = 0;
    ohacp_dev_tws_role(&p->ear[i].dev, OHACP_TWS_SECONDARY);
    periph_pair_link(p, 1, now_ms);
    periph_logf(&p->ear[i], "* The %s earbud is back", side[i]);
}

void periph_pair_tick(periph_pair_t *p, uint32_t now_ms)
{
    unsigned i;
    clocks(p, now_ms);
    if (p->moving && (uint32_t)(now_ms - p->moved_ms) >= p->gap_ms) {
        p->moving = 0;
        periph_set_call(periph_pair_primary(p), p->call_state, p->route, p->sco);
    }
    deliver(p);
    for (i = 0; i < 2u; i++) {
        if (!p->off[i]) {
            periph_tick(&p->ear[i], at(p, i, now_ms));
        }
    }
    if (p->preparing && ohacp_dev_tws_prepare(&periph_pair_primary(p)->dev)) {
        swap(p, 1);
    }
}

int periph_pair_command(periph_pair_t *p, const char *line, uint32_t now_ms)
{
    char cmd[16] = "", arg[16] = "";
    uint32_t ms;
    clocks(p, now_ms);
    if (sscanf(line, "%15s %15s", cmd, arg) >= 1) {
        ms = arg[0] != '\0' ? (uint32_t)strtoul(arg, NULL, 10) : GAP_MS;
        if (strcmp(cmd, "switch") == 0) {
            periph_pair_switch(p, ms, now_ms);
            return 0;
        }
        if (strcmp(cmd, "lose") == 0) {
            periph_pair_lose(p, arg[0] != '\0' ? ms : 3000u, now_ms);
            return 0;
        }
        if (strcmp(cmd, "return") == 0) {
            periph_pair_return(p, now_ms);
            return 0;
        }
        if (strcmp(cmd, "status") == 0) {
            periph_logf(periph_pair_primary(p), "  primary: %s, other earbud: %s; %u messages between them (%lu bytes)",
                        side[p->primary], p->off[1u - p->primary] ? "off" : p->link ? "connected" : "apart",
                        p->sent, (unsigned long)p->bytes);
        }
        if (p->moving) { /* the call has not arrived: what the user does with it is done later */
            p->moving = 0;
            periph_set_call(periph_pair_primary(p), p->call_state, p->route, p->sco);
        }
    }
    return periph_command(periph_pair_primary(p), line, periph_pair_clock(p, now_ms));
}
