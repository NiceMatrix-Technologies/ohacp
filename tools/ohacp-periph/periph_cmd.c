/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* ohacp-periph console commands: the wearer's button and the phone call, simulated. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ohacp/ohacp_registry.h"
#include "periph.h"

static const char *const help[] = {
    "Commands:",
    "  accept | reject        confirm or refuse a pending binding (the wearer's button)",
    "  call in | out [number] incoming / outgoing call (ringing), with the other party's number",
    "  answer                 call active, audio on the earphone",
    "  hold | resume          put the call on hold / back to active",
    "  route ear | phone      move call audio to the earphone / to the phone",
    "  codec msbc | cvsd      call codec for the next call state",
    "  hangup                 call ended",
    "  stall <ms>             simulate a BLE stall: nothing sent for <ms>",
    "  anc off | on | transp  listening mode changed on the earphone (its button)",
    "  latency on | off       low latency switched on the earphone (its button)",
    "  wear l | r on | off    an earbud is put on / taken off",
    "  case l | r on | off    an earbud is put into the case / taken out",
    "  battery <l> <r> <c>    battery level of the earbuds and the case",
    "  status                 link, call, recording and traffic",
    "  switch [ms]            (--tws) the other earbud becomes primary, call audio away for [ms] (150)",
    "  lose [ms]              (--tws) the primary loses power without warning (3000)",
    "  return                 (--tws) the lost earbud is switched on again",
    "  reset                  factory reset: erase every binding and the capture policy",
    "  quit",
    NULL};

static const char *call_name(uint8_t s)
{
    static const char *const names[] = {"idle", "incoming", "outgoing", "active", "held"};
    return s < 5u ? names[s] : "?";
}

static void status(periph_t *p)
{
    const ohacp_dev_rec_t *r = &p->dev.rec;
    unsigned i, bound = 0;
    for (i = 0; i < OHACP_CFG_BIND_SLOTS; i++) {
        bound += p->bound[i];
    }
    periph_logf(p, "  link: %s, ATT MTU %u, bindings %u/%u", p->connected ? "connected" : "idle",
                (unsigned)p->mtu, bound, (unsigned)OHACP_CFG_BIND_SLOTS);
    periph_logf(p, "  call: %s, route %s, codec %s", call_name(p->call_state),
                p->route == OHACP_ROUTE_DEVICE ? "ear" : p->route == OHACP_ROUTE_OTHER ? "phone" : "-",
                p->sco == OHACP_SCO_CVSD ? "CVSD" : p->sco == OHACP_SCO_MSBC ? "mSBC" : "-");
    if (r->state == OHACP_RECSTATE_STOPPED) {
        periph_logf(p, "  recording: none");
    } else {
        periph_logf(p, "  recording %lu: state %u, retention %u, segment %u layout %u %lu Hz",
                    (unsigned long)r->id, (unsigned)r->state, (unsigned)r->retention,
                    (unsigned)r->cap.number, (unsigned)r->cap.cfg.layout,
                    (unsigned long)ohacp_rate_hz(r->cap.cfg.rate));
    }
#if OHACP_DEV_AUTO
    periph_logf(p, "  capture policy: %s, flash: %s", r->policy_on ? "record every call" : "off",
                p->flash_sectors > 0u ? "on" : "none");
#endif
    periph_logf(p, "  traffic: %lu notifications (%lu bytes) sent, %lu writes received",
                (unsigned long)p->tx_pkts, (unsigned long)p->tx_bytes, (unsigned long)p->rx_pkts);
}

/* Applies a call state, keeping route and codec unless the state implies them. */
static void call(periph_t *p, uint8_t state)
{
    uint8_t route = state == OHACP_CALL_IDLE ? OHACP_ROUTE_NONE
                    : p->route == OHACP_ROUTE_NONE ? OHACP_ROUTE_DEVICE : p->route;
    uint8_t sco = p->sco == OHACP_SCO_UNKNOWN ? OHACP_SCO_MSBC : p->sco;
    periph_set_call(p, state, route, sco);
    periph_logf(p, "* Call %s", call_name(state));
}

int periph_command(periph_t *p, const char *line, uint32_t now_ms)
{
    char cmd[16] = "", arg[16] = "", number[40] = "";
    unsigned i;
    p->now_ms = now_ms;
    if (sscanf(line, "%15s %15s %39[^\r\n]", cmd, arg, number) < 1) {
        return 0;
    }
    if (strcmp(cmd, "quit") == 0 || strcmp(cmd, "exit") == 0) {
        return 1;
    } else if (strcmp(cmd, "accept") == 0 || strcmp(cmd, "reject") == 0) {
        ohacp_dev_bind_confirm(&p->dev, cmd[0] == 'a');
    } else if (strcmp(cmd, "call") == 0 && (strcmp(arg, "in") == 0 || strcmp(arg, "out") == 0)) {
        call(p, arg[0] == 'i' ? OHACP_CALL_INCOMING : OHACP_CALL_OUTGOING);
        ohacp_dev_set_call_number(&p->dev, arg[0] == 'i' ? OHACP_CALLDIR_INCOMING : OHACP_CALLDIR_OUTGOING, number,
                                  strlen(number));
    } else if (strcmp(cmd, "answer") == 0 || strcmp(cmd, "resume") == 0) {
        call(p, OHACP_CALL_ACTIVE);
    } else if (strcmp(cmd, "hold") == 0) {
        call(p, OHACP_CALL_HELD);
    } else if (strcmp(cmd, "hangup") == 0) {
        call(p, OHACP_CALL_IDLE);
        p->sco = OHACP_SCO_UNKNOWN;
    } else if (strcmp(cmd, "route") == 0 && (strcmp(arg, "ear") == 0 || strcmp(arg, "phone") == 0)) {
        p->route = arg[0] == 'e' ? OHACP_ROUTE_DEVICE : OHACP_ROUTE_OTHER;
        periph_set_call(p, p->call_state, p->call_state == OHACP_CALL_IDLE ? OHACP_ROUTE_NONE
                                                                           : p->route, p->sco);
        periph_logf(p, "* Call audio on the %s", arg);
    } else if (strcmp(cmd, "codec") == 0 && (strcmp(arg, "msbc") == 0 || strcmp(arg, "cvsd") == 0)) {
        p->sco = arg[0] == 'm' ? OHACP_SCO_MSBC : OHACP_SCO_CVSD;
        if (p->call_state != OHACP_CALL_IDLE) {
            periph_set_call(p, p->call_state, p->route, p->sco);
        }
        periph_logf(p, "* Call codec %s", arg);
    } else if (strcmp(cmd, "stall") == 0 && arg[0] != '\0') {
        unsigned long ms = strtoul(arg, NULL, 10);
        p->stall_from_ms = now_ms;
        p->stall_ms = (uint32_t)(ms > 600000ul ? 600000ul : ms);
        periph_logf(p, "* BLE stalled for %lu ms", (unsigned long)p->stall_ms);
    } else if (strcmp(cmd, "anc") == 0 && (strcmp(arg, "off") == 0 || strcmp(arg, "on") == 0 ||
                                           strcmp(arg, "transp") == 0)) {
        periph_listen(p, arg[0] == 't' ? OHACP_LISTEN_TRANSPARENCY : arg[1] == 'n' ? OHACP_LISTEN_ANC
                                                                                   : OHACP_LISTEN_OFF);
    } else if (periph_settings_command(p, cmd, arg, number)) {
        return 0;
    } else if (strcmp(cmd, "status") == 0) {
        status(p);
    } else if (strcmp(cmd, "reset") == 0) {
        ohacp_dev_factory_reset(&p->dev);
        periph_logf(p, "* Factory reset: bindings and capture policy erased");
    } else {
        for (i = 0; help[i] != NULL; i++) {
            periph_logf(p, "%s", help[i]);
        }
    }
    return 0;
}
