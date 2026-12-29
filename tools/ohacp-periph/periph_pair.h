/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Two emulated earbuds as one device (spec 5.8, ADR-0017): each is a periph_t with the real device
 * core, joined by a simulated link with latency. Each runs on its own clock, like real chips. The
 * phone talks to periph_pair_primary(); after `dropped` was set its Bluetooth connection is gone.
 */
#ifndef OHACP_PERIPH_PAIR_H
#define OHACP_PERIPH_PAIR_H

#include "periph.h"

#define PERIPH_PAIR_QUEUE 32u

typedef struct {
    uint32_t due_ms;
    uint16_t len;
    uint8_t to;
    uint8_t data[OHACP_DEV_TWS_MSG_MAX];
} periph_pair_msg_t;

typedef struct periph_pair {
    periph_t ear[2];           /* 0 left, 1 right */
    periph_cfg_t cfg[2];
    uint8_t off[2];            /* powered off */
    uint8_t primary;
    uint8_t dropped;           /* the phone's link ended (the shell clears it) */
    uint32_t skew[2];          /* clock of each earbud minus now_ms */
    uint32_t now_ms;
    /* link between the earbuds */
    uint8_t link;
    uint32_t latency_ms;       /* default 20 */
    uint8_t busy;              /* refuse that many of the next messages */
    periph_pair_msg_t queue[PERIPH_PAIR_QUEUE];
    unsigned nqueue;
    unsigned sent, largest;    /* statistics */
    uint32_t bytes;
    /* a role switch: announced, then without call audio for gap_ms */
    uint8_t preparing;
    uint8_t moving;            /* the call is on its way to the new primary */
    uint32_t gap_ms, moved_ms;
    uint8_t call_state, route, sco;
} periph_pair_t;

/* cfg describes the left earbud; the right one gets ".right" appended to its files and the same
 * device_id. 0 on success. The pair is large: allocate it statically. */
int periph_pair_init(periph_pair_t *p, const periph_cfg_t *cfg, uint32_t now_ms);
void periph_pair_close(periph_pair_t *p);

periph_t *periph_pair_primary(periph_pair_t *p);
/* now_ms on the clock of the current primary: for the periph_* calls of the BLE side. */
uint32_t periph_pair_clock(const periph_pair_t *p, uint32_t now_ms);
/* Every ~10 ms: both earbuds, the link between them, a role switch in progress. */
void periph_pair_tick(periph_pair_t *p, uint32_t now_ms);

/* Planned switch (low battery, weak signal, into the case): call audio is away for gap_ms. */
void periph_pair_switch(periph_pair_t *p, uint32_t gap_ms, uint32_t now_ms);
/* The primary loses power without warning; the other earbud has the call after gap_ms. */
void periph_pair_lose(periph_pair_t *p, uint32_t gap_ms, uint32_t now_ms);
/* The earbud that was off starts again (its RAM is empty) and becomes secondary. */
void periph_pair_return(periph_pair_t *p, uint32_t now_ms);
/* The link between the earbuds fails or comes back while both run. */
void periph_pair_link(periph_pair_t *p, int up, uint32_t now_ms);

/* Console: switch [ms] | lose [ms] | return | everything of periph_command() for the primary. */
int periph_pair_command(periph_pair_t *p, const char *line, uint32_t now_ms);

/* port.tws_send of an earbud in a pair (periph.c). */
int periph_pair_send(void *user, const uint8_t *msg, uint16_t len);

#endif /* OHACP_PERIPH_PAIR_H */
