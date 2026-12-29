/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* The emulated earphone's own settings and state (spec 3.11, 3.12), in memory: what the firmware of a
 * chip keeps and applies. The console changes them as the wearer would. */
#include <stdlib.h>
#include <string.h>

#include "ohacp/ohacp_registry.h"
#include "periph.h"

#if OHACP_CFG_SETTINGS

/* Offered: entries id, length, bytes (spec 3.11). */
static const uint8_t offered[] = {
    OHACP_SET_EQ_PRESET, 6, OHACP_EQ_DEFAULT, OHACP_EQ_BASS, OHACP_EQ_TREBLE, OHACP_EQ_VOCAL, OHACP_EQ_ROCK, OHACP_EQ_CUSTOM,
    OHACP_SET_EQ_CUSTOM, 11, 12, 62, 0, 250, 0, 232, 3, 160, 15, 128, 62, /* 12 dB; 62, 250, 1000, 4000, 16000 Hz */
    OHACP_SET_KEYS, 5, OHACP_GESTURE_TAP | OHACP_GESTURE_DOUBLE_TAP | OHACP_GESTURE_TRIPLE_TAP | OHACP_GESTURE_LONG_PRESS,
    0xFF, 0x03, 0, 0, /* functions 0-9 */
    OHACP_SET_WEAR_DETECTION, 0,
    OHACP_SET_LOW_LATENCY, 0,
    OHACP_SET_MULTIPOINT, 0,
    OHACP_SET_AUTO_OFF, 5, 0, 10, 30, 60, 120,
    OHACP_SET_PROMPT_VOLUME, 1, 10,
    OHACP_SET_PROMPT_LANGUAGE, 10, 'e', 'n', ',', 'z', 'h', '-', 'H', 'a', 'n', 's',
    OHACP_SET_NAME, 1, 32};

static const uint8_t factory[] = {
    OHACP_SET_EQ_PRESET, 1, OHACP_EQ_DEFAULT,
    OHACP_SET_EQ_CUSTOM, 5, 0, 0, 0, 0, 0,
    OHACP_SET_KEYS, 8, OHACP_KEY_PLAY_PAUSE, OHACP_KEY_PLAY_PAUSE, OHACP_KEY_PREVIOUS, OHACP_KEY_NEXT,
    OHACP_KEY_NONE, OHACP_KEY_ASSISTANT, OHACP_KEY_LISTEN_MODE, OHACP_KEY_LISTEN_MODE,
    OHACP_SET_WEAR_DETECTION, 1, 1,
    OHACP_SET_LOW_LATENCY, 1, 0,
    OHACP_SET_MULTIPOINT, 1, 1,
    OHACP_SET_AUTO_OFF, 1, 30,
    OHACP_SET_PROMPT_VOLUME, 1, 5,
    OHACP_SET_PROMPT_LANGUAGE, 1, 0,
    OHACP_SET_NAME, 14, 'O', 'H', 'A', 'C', 'P', ' ', 'e', 'm', 'u', 'l', 'a', 't', 'o', 'r'};

void periph_settings_init(periph_t *p)
{
    ohacp_setting_iter_t it;
    ohacp_setting_t s;
    ohacp_setting_iter_init(&it, factory, sizeof factory);
    while (ohacp_setting_next(&it, &s) == 1) {
        p->own_len[s.id] = s.len;
        memcpy(p->own[s.id], s.val, s.len);
    }
}

void periph_settings_caps(periph_t *p)
{
    p->caps.settings = offered;
    p->caps.settings_len = (uint16_t)sizeof offered;
    p->caps.actions = (1u << (OHACP_ACTION_FIND - 1u)) | (1u << (OHACP_ACTION_FACTORY_RESET - 1u));
    p->caps.find_parts = OHACP_PART_LEFT | OHACP_PART_RIGHT;
}

int periph_own_get(void *user, uint8_t id, uint8_t *buf, uint8_t cap)
{
    const periph_t *p = user;
    if (id >= PERIPH_OWN_N || p->own_len[id] > cap) {
        return -1;
    }
    memcpy(buf, p->own[id], p->own_len[id]);
    return p->own_len[id];
}

int periph_own_set(void *user, uint8_t id, const uint8_t *val, uint8_t len)
{
    periph_t *p = user;
    if (id >= PERIPH_OWN_N || len > sizeof p->own[0]) {
        return -1;
    }
    memcpy(p->own[id], val, len);
    p->own_len[id] = len;
    periph_logf(p, "* Setting %u changed", (unsigned)id);
    return 0;
}

int periph_action(void *user, uint8_t action, uint8_t arg)
{
    periph_t *p = user;
    if (action == OHACP_ACTION_FIND) {
        periph_logf(p, arg == 0u ? "* Find: quiet" : "* Find: beep%s%s", (arg & OHACP_PART_LEFT) != 0u ? " left" : "",
                    (arg & OHACP_PART_RIGHT) != 0u ? " right" : "");
    } else {
        periph_settings_init(p);
        periph_logf(p, "* Factory reset by the app");
    }
    return 0;
}

/* "wear l | r on | off", "case l | r on | off", "battery <l> <r> <case>", "latency on | off". */
int periph_settings_command(periph_t *p, const char *cmd, const char *arg, const char *rest)
{
    ohacp_device_state_t *s = &p->own_state;
    unsigned side = arg[0] == 'r' ? 1u : 0u;
    int on = strcmp(rest, "on") == 0;
    if (strcmp(cmd, "battery") == 0) {
        char *end;
        s->part[0].level = (uint8_t)strtoul(arg, NULL, 10);
        s->part[1].level = (uint8_t)strtoul(rest, &end, 10);
        s->part[2].level = (uint8_t)strtoul(end, NULL, 10);
    } else if (strcmp(cmd, "wear") == 0) {
        s->part[side].state = on ? OHACP_PARTSTATE_WORN : 0u;
    } else if (strcmp(cmd, "case") == 0) {
        s->part[side].state = on ? OHACP_PARTSTATE_IN_CASE | OHACP_PARTSTATE_CHARGING : 0u;
    } else if (strcmp(cmd, "latency") == 0) {
        p->own[OHACP_SET_LOW_LATENCY][0] = (uint8_t)(strcmp(arg, "on") == 0);
        ohacp_dev_setting_changed(&p->dev, OHACP_SET_LOW_LATENCY);
        periph_logf(p, "* Low latency %s", arg);
        return 1;
    } else {
        return 0;
    }
    ohacp_dev_set_state(&p->dev, s);
    periph_logf(p, "* State: battery %u %u %u", (unsigned)s->part[0].level, (unsigned)s->part[1].level,
                (unsigned)s->part[2].level);
    return 1;
}

void periph_settings_start(periph_t *p)
{
    if (p->own_state.part[0].level == 0u) {
        p->own_state.part[0].level = 80;
        p->own_state.part[1].level = 75;
        p->own_state.part[2].level = 60;
    }
    ohacp_dev_set_state(&p->dev, &p->own_state);
}

#else

int periph_settings_command(periph_t *p, const char *cmd, const char *arg, const char *rest)
{
    (void)p, (void)cmd, (void)arg, (void)rest;
    return 0;
}

#endif
