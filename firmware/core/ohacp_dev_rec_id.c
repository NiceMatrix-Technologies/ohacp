/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Recording identifiers (spec 5.1): unique for the life of the device_id, because clients take a
 * known identifier for a recording they already have. With setting storage: a counter, kept
 * through reboots and factory resets. It starts at a random value, so that a device whose settings
 * were wiped (while its device_id was kept) does not count through the same numbers again.
 * Without setting storage, or when it fails: random numbers.
 *
 * What is stored is the first identifier not reserved; identifiers are reserved in blocks while the
 * phone rings, so that no setting is written during the call. A reboot skips the rest of a block.
 * Stored blob: version u8 (1), first free identifier u32. Never 0 (clients use it for "none").
 */
#include "ohacp_dev_priv.h"

#include "ohacp/ohacp_registry.h"

#define BLOB_VERSION 1u
#define BLOB_LEN     5u
#define ID_MASK      0x7FFFFFFFu /* the top bit tells the two earbuds apart */
#define RIGHT_BIT    0x80000000u
#define BLOCK        16u
#define LOW          8u /* the next call gets a new block */

static uint32_t random_id(ohacp_dev_t *d)
{
    uint8_t rnd[4];
    uint32_t id;
    d->port.random(d->port.user, rnd, 4);
    id = ohacp_get_u32(rnd) & ID_MASK;
    return id != 0u ? id : 1u;
}

static uint32_t after(uint32_t id, uint32_t n)
{
    id = (id + n) & ID_MASK;
    return id >= n ? id : id + 1u; /* wrapped: skips 0 */
}

/* Makes sure the next BLOCK identifiers are not used again after a reboot. 0 on success. */
static int reserve(ohacp_dev_t *d)
{
    ohacp_dev_rec_t *r = &d->rec;
    uint8_t blob[BLOB_LEN];
    if (d->port.setting_load == NULL || d->port.setting_store == NULL) {
        return -1;
    }
    if (r->id_next == 0u) {
        r->id_next = random_id(d);
    }
    blob[0] = BLOB_VERSION;
    ohacp_put_u32(blob + 1, after(r->id_next, BLOCK));
    if (d->port.setting_store(d->port.user, OHACP_SETTING_RECORDING_ID, blob, (uint16_t)sizeof blob) != 0) {
        return -1;
    }
    r->id_left = BLOCK;
    return 0;
}

void ohacp_dev_rec_id_load(ohacp_dev_t *d)
{
    uint8_t blob[BLOB_LEN];
    if (d->port.setting_load != NULL &&
        d->port.setting_load(d->port.user, OHACP_SETTING_RECORDING_ID, blob, (uint16_t)sizeof blob) ==
            (int)BLOB_LEN &&
        blob[0] == BLOB_VERSION) {
        d->rec.id_next = ohacp_get_u32(blob + 1) & ID_MASK; /* 0: as if nothing were stored */
    }
}

void ohacp_dev_rec_id_call(ohacp_dev_t *d)
{
    uint8_t i;
    if (d->rec.id_left >= LOW || (d->call.state != OHACP_CALL_INCOMING && d->call.state != OHACP_CALL_OUTGOING)) {
        return;
    }
    for (i = 0; i < OHACP_CFG_BIND_SLOTS; i++) {
        if (d->bindings[i].used) {
            (void)reserve(d); /* on failure ohacp_dev_rec_id_new tries again */
            return;
        }
    }
}

uint32_t ohacp_dev_rec_id_new(ohacp_dev_t *d)
{
    ohacp_dev_rec_t *r = &d->rec;
    uint32_t id;
    if (r->id_left == 0u && reserve(d) != 0) {
        id = random_id(d);
    } else {
        id = r->id_next;
        r->id_next = after(id, 1u);
        r->id_left--;
    }
    return d->cfg.component == OHACP_COMPONENT_RIGHT ? id | RIGHT_BIT : id;
}
