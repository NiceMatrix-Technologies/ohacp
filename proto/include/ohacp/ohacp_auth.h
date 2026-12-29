/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * OHACP security constructions on top of AES-128 / CMAC (spec 6.4-6.6): authentication MACs and
 * session key, request tags with replay counter, and audio frame encryption (AES-CTR).
 */
#ifndef OHACP_AUTH_H
#define OHACP_AUTH_H

#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_crypto.h"

#define OHACP_KEY_LEN        16u
#define OHACP_NONCE_LEN      8u
#define OHACP_DEVICE_ID_LEN  8u
#define OHACP_AUTH_MAC_LEN   8u
#define OHACP_AUTH_CTX_LEN   25u
#define OHACP_REQ_WINDOW     1024u

/* ctx = binding_id || nonce_c || nonce_d || device_id */
void ohacp_auth_ctx(uint8_t ctx[25], uint8_t binding_id, const uint8_t nonce_c[8],
                    const uint8_t nonce_d[8], const uint8_t device_id[8]);

/*
 * Derives mac_d = CMAC8(K, "OHACP-D"||ctx), mac_c = CMAC8(K, "OHACP-C"||ctx) and
 * SK = CMAC(K, "OHACP-S"||ctx). Any output pointer may be NULL.
 */
void ohacp_auth_derive(const uint8_t key[16], const uint8_t ctx[25], uint8_t mac_d[8],
                       uint8_t mac_c[8], uint8_t sk[16]);

/* Restores the 32-bit request counter from seq; OHACP_OK if 1 <= full - last <= 1024. */
int ohacp_req_counter(uint32_t last, uint16_t seq, uint32_t *full);

/* tag = CMAC(SK, "OHACP-R" || counter(u32 LE) || msg)[0..3]; msg excludes the tag. */
void ohacp_req_tag(const ohacp_aes128_t *sk, uint32_t counter, const uint8_t *msg, size_t len,
                   uint8_t tag[4]);

/*
 * Verifies an authenticated request (session != 0) including its trailing tag.
 * On success returns OHACP_OK and stores the accepted counter in *last.
 * Returns OHACP_E_MALFORMED for short messages and OHACP_E_AUTH for a bad counter or tag.
 */
int ohacp_req_verify(const ohacp_aes128_t *sk, uint32_t *last, const uint8_t *msg, size_t len);

/* Encrypts or decrypts (same operation) one audio frame in place with AES-CTR (spec 6.6). */
void ohacp_audio_crypt(const ohacp_aes128_t *sk, uint32_t recording_id, uint8_t track,
                       uint32_t seq, uint8_t *frame, size_t len);

/* Encrypts or decrypts the number of the other party of a recorded call in place (spec 5.12, 6.6). */
void ohacp_number_crypt(const ohacp_aes128_t *sk, uint32_t recording_id, uint8_t *number, size_t len);

#endif /* OHACP_AUTH_H */
