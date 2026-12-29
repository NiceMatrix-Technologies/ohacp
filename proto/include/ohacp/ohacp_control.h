/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Control message headers (spec 3.1). Requests: [opcode][session][seq u16][body][tag(4) if
 * session != 0]. Responses: [opcode][session][seq u16][status][body]. Events: [code][session][body].
 */
#ifndef OHACP_CONTROL_H
#define OHACP_CONTROL_H

#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_wire.h"

#define OHACP_REQ_HDR_LEN   4u
#define OHACP_RSP_HDR_LEN   5u
#define OHACP_EVT_HDR_LEN   2u
#define OHACP_REQ_TAG_LEN   4u
#define OHACP_EVENT_MIN     0x80u

typedef struct {
    uint8_t opcode;
    uint8_t session;
    uint16_t seq;
    const uint8_t *body;
    size_t body_len;
    const uint8_t *tag;  /* NULL when session == 0 */
} ohacp_req_t;

typedef struct {
    uint8_t opcode;
    uint8_t session;
    uint16_t seq;
    uint8_t status;
    const uint8_t *body;
    size_t body_len;
} ohacp_rsp_t;

typedef struct {
    uint8_t code;
    uint8_t session;
    const uint8_t *body;
    size_t body_len;
} ohacp_evt_t;

/* Parsers return OHACP_OK or OHACP_E_MALFORMED. */
int ohacp_req_parse(const uint8_t *msg, size_t len, ohacp_req_t *out);
int ohacp_rsp_parse(const uint8_t *msg, size_t len, ohacp_rsp_t *out);
int ohacp_evt_parse(const uint8_t *msg, size_t len, ohacp_evt_t *out);
/* Device -> client control messages: 1 if the message is an event, 0 if a response. */
int ohacp_ctl_is_event(const uint8_t *msg, size_t len);

/* Header writers; the caller then writes the body (and, for requests, appends the tag). */
void ohacp_req_write_hdr(ohacp_wr_t *w, uint8_t opcode, uint8_t session, uint16_t seq);
void ohacp_rsp_write_hdr(ohacp_wr_t *w, uint8_t opcode, uint8_t session, uint16_t seq,
                         uint8_t status);
void ohacp_evt_write_hdr(ohacp_wr_t *w, uint8_t code, uint8_t session);

#endif /* OHACP_CONTROL_H */
