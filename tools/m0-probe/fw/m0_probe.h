/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * M0 firmware probe (docs/m0, tests T1 and T5): measures how much BLE notification throughput a
 * chip sustains during a call, and whether writing Flash during a call disturbs it. Test-only
 * GATT service (not OHACP; UUIDs in tools/m0-probe/README.md):
 *   DATA (notify)  probe packets: seq u32, t_us u32 (device time), backlog u32, then filler
 *   CTRL (write)   commands, see M0_PROBE_OP_*
 *   STAT (read)    counters, m0_probe_stats() (M0_PROBE_STAT_LEN bytes, little endian)
 *
 * Portable C99, no allocation, no floating point. The vendor port provides the notification
 * call and a microsecond clock; Flash and GPIO hooks are optional. Call m0_probe_poll() often
 * (every BLE TX-complete event and from a 1-10 ms timer): it sends while the stack accepts.
 */
#ifndef M0_PROBE_H
#define M0_PROBE_H

#include <stddef.h>
#include <stdint.h>

#define M0_PROBE_HDR       12u
#define M0_PROBE_PKT_MAX   244u  /* ATT MTU 247 - 3 */
#define M0_PROBE_STAT_LEN  48u
#define M0_PROBE_FLASH_PAGE_MAX 256u

/* CTRL commands (first byte), all little endian */
#define M0_PROBE_OP_START       0x01u /* mode u8, rate_kbps u16, payload u16 (0 = MTU - 3), seconds u16 (0 = until STOP) */
#define M0_PROBE_OP_STOP        0x02u
#define M0_PROBE_OP_RESET_STATS 0x03u
#define M0_PROBE_OP_FLASH_START 0x10u /* mode u8, rate_kbps u16 */
#define M0_PROBE_OP_FLASH_STOP  0x11u

#define M0_PROBE_MODE_BEST_EFFORT 0u  /* send whenever the stack accepts: upper bound */
#define M0_PROBE_MODE_FIXED_RATE  1u  /* token bucket at rate_kbps: backlog shows if it keeps up */

#define M0_PROBE_FLASH_ERASE_AS_YOU_GO 0u /* erase a sector when the next one is needed */
#define M0_PROBE_FLASH_PREERASED       1u /* erase the whole region at FLASH_START, then program only */

typedef struct {
    /* Queues one notification on DATA; returns 0 if accepted, non-zero if the stack is busy. */
    int (*notify)(void *user, const uint8_t *data, size_t len);
    uint64_t (*now_us)(void *user);
    /* Optional Flash region for T5 (NULL = no Flash test): sectors x sector_size bytes. */
    int (*flash_erase)(void *user, uint32_t sector);
    int (*flash_prog)(void *user, uint32_t addr, const uint8_t *data, size_t len);
    uint32_t flash_sectors;
    uint32_t flash_sector_size;
    uint32_t flash_page;     /* bytes per flash_prog call, 1..M0_PROBE_FLASH_PAGE_MAX, divides sector_size */
    /* Optional: GPIO high (1) / low (0) around Flash operations, for a logic analyser. */
    void (*gpio_mark)(void *user, int level);
    void *user;
} m0_probe_port_t;

typedef struct {
    uint32_t packets;        /* accepted notifications */
    uint32_t bytes;          /* accepted payload bytes (incl. header) */
    uint32_t rejects;        /* notify() refusals */
    uint32_t max_block_us;   /* longest time from a refusal to the next acceptance */
    uint32_t max_backlog;    /* fixed rate: largest number of bytes owed */
    uint32_t backlog;        /* fixed rate: bytes owed now */
    uint32_t flash_erases, flash_progs, flash_errors;
    uint32_t max_erase_us, max_prog_us;
    uint32_t flash_lag_max;  /* Flash test: largest number of bytes behind its rate */
} m0_probe_stats_t;

typedef struct {
    m0_probe_port_t port;
    uint16_t att_mtu;
    uint8_t connected;
    /* sender */
    uint8_t running, mode;
    uint16_t rate_kbps, payload;
    uint32_t seconds;
    uint64_t start_us, last_us, blocked_since_us;
    uint8_t blocked;
    uint64_t owed_bits;      /* fixed rate: credit in bits */
    uint32_t seq;
    uint8_t pkt[M0_PROBE_PKT_MAX];
    /* Flash test */
    uint8_t flash_running, flash_mode;
    uint16_t flash_kbps;
    uint64_t flash_last_us, flash_owed_bits;
    uint32_t flash_addr;     /* next byte to program, relative */
    uint32_t flash_erased_to;/* bytes [flash_addr, flash_erased_to) are erased */
    uint8_t flash_preparing; /* PREERASED: erasing the region before programming starts */
    uint8_t flash_buf[M0_PROBE_FLASH_PAGE_MAX];
    m0_probe_stats_t st;
} m0_probe_t;

void m0_probe_init(m0_probe_t *p, const m0_probe_port_t *port);
void m0_probe_connected(m0_probe_t *p, uint16_t att_mtu);
void m0_probe_mtu_changed(m0_probe_t *p, uint16_t att_mtu);
void m0_probe_disconnected(m0_probe_t *p);
/* A CTRL write; returns 0, or -1 for an unknown or malformed command (respond with an ATT error
 * if the stack allows it). */
int m0_probe_ctrl(m0_probe_t *p, const uint8_t *data, size_t len);
/* Sends what is due and runs the Flash test; non-blocking apart from the port calls. */
void m0_probe_poll(m0_probe_t *p);
/* STAT characteristic value. */
void m0_probe_stats(const m0_probe_t *p, uint8_t out[M0_PROBE_STAT_LEN]);

#endif /* M0_PROBE_H */
