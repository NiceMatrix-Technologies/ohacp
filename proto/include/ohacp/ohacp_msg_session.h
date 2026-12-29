/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Message bodies for connection setup (spec 2.3, 3.4, 6.3): Info characteristic, HELLO, and the
 * BIND_RESULT event. Readers validate lengths and point into the input buffer (no copies of
 * strings). Writers emit the body only; the caller writes the control header first.
 */
#ifndef OHACP_MSG_SESSION_H
#define OHACP_MSG_SESSION_H

#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_wire.h"

#define OHACP_INFO_LEN          16u
#define OHACP_HELLO_REQ_LEN     5u
#define OHACP_HELLO_RSP_LEN     12u
#define OHACP_CLIENT_NAME_MAX   32u
#define OHACP_CLIENT_RX_MIN     1024u
#define OHACP_DEV_TX_MAX        1024u
#define OHACP_DEV_RX_MIN        64u

typedef struct {
    uint8_t proto_major;
    uint8_t proto_minor;
    uint8_t flags;
    uint8_t component;
    uint16_t rx_max_msg;
    uint16_t coc_psm;
    uint8_t device_id[8];
} ohacp_info_t;

/* Accepts values longer than 16 bytes (extensions are ignored). */
int ohacp_info_read(const uint8_t *p, size_t len, ohacp_info_t *out);
void ohacp_info_write(ohacp_wr_t *w, const ohacp_info_t *in);

typedef struct {
    uint8_t min_major;
    uint8_t max_major;
    uint8_t max_minor;
    uint16_t client_rx_max;
    const uint8_t *client_name; /* optional, may be NULL */
    uint8_t client_name_len;
} ohacp_hello_req_t;

int ohacp_hello_req_read(const uint8_t *body, size_t len, ohacp_hello_req_t *out);
void ohacp_hello_req_write(ohacp_wr_t *w, const ohacp_hello_req_t *in);

typedef struct {
    uint8_t major;
    uint8_t minor;
    uint16_t dev_rx_max;
    uint16_t dev_tx_max;
    uint8_t max_outstanding;
    uint8_t max_sessions;
    uint32_t features;
} ohacp_hello_rsp_t;

int ohacp_hello_rsp_read(const uint8_t *body, size_t len, ohacp_hello_rsp_t *out);
void ohacp_hello_rsp_write(ohacp_wr_t *w, const ohacp_hello_rsp_t *in);

typedef struct {
    uint8_t binding_id;
    uint8_t status;
    uint8_t permissions;
} ohacp_bind_result_t;

int ohacp_bind_result_read(const uint8_t *body, size_t len, ohacp_bind_result_t *out);

#endif /* OHACP_MSG_SESSION_H */
