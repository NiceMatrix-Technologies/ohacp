/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Device settings, state and actions (spec 3.11, 3.12, ADR-0019). What a device offers (SETTING_CAP)
 * and what is set are both lists of entries: id u8, length u8, bytes; the meaning of the bytes follows
 * from the id (spec 3.11). Both sides use the same check of a value against what is offered.
 */
#ifndef OHACP_MSG_SETTINGS_H
#define OHACP_MSG_SETTINGS_H

#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_wire.h"

#define OHACP_SETTING_VALUE_MAX 32u /* longest value: a name */
#define OHACP_EQ_BANDS_MAX      10u
#define OHACP_GESTURES_MAX      6u

typedef struct {
    const uint8_t *p;
    size_t left;
} ohacp_setting_iter_t;

typedef struct {
    uint8_t id;          /* OHACP_SET_*, or one this version does not know: skip it */
    uint8_t len;
    const uint8_t *val;
} ohacp_setting_t;

void ohacp_setting_iter_init(ohacp_setting_iter_t *it, const uint8_t *list, size_t len);
/* 1 = an entry, 0 = end, OHACP_E_MALFORMED = cut short. */
int ohacp_setting_next(ohacp_setting_iter_t *it, ohacp_setting_t *out);
/* The entry with this id: 1, or 0 if there is none. */
int ohacp_setting_find(const uint8_t *list, size_t len, uint8_t id, ohacp_setting_t *out);
void ohacp_setting_write(ohacp_wr_t *w, uint8_t id, const uint8_t *val, uint8_t len);

/*
 * 1 when an offer makes sense (what a client may show and a device may declare). ohacp_caps_read_settings
 * keeps only such offers; a device's own table is constant: tools/caps-page and tools/conformance check it.
 */
int ohacp_setting_cap_valid(const ohacp_setting_t *cap);
/* 1 when val is one of the values cap offers; cap: one that ohacp_setting_cap_valid accepts. */
int ohacp_setting_valid(const ohacp_setting_t *cap, const ohacp_setting_t *val);
/* 1 for settings that may touch the phone link: refused during a call (spec 3.11). */
int ohacp_setting_link(uint8_t id);

/* DEVICE_STATE: left (or the whole device), right, charging case. */
#define OHACP_DEVICE_STATE_LEN 6u
#define OHACP_LEVEL_UNKNOWN    0xFFu
typedef struct {
    struct {
        uint8_t level;  /* percent, or OHACP_LEVEL_UNKNOWN */
        uint8_t state;  /* OHACP_PARTSTATE_* */
    } part[3];          /* bit number of OHACP_PART_* */
} ohacp_device_state_t;

void ohacp_device_state_write(ohacp_wr_t *w, const ohacp_device_state_t *in);
int ohacp_device_state_read(const uint8_t *body, size_t len, ohacp_device_state_t *out);

#endif /* OHACP_MSG_SETTINGS_H */
