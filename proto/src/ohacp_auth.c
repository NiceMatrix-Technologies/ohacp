/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
#include "ohacp/ohacp_auth.h"

#include <string.h>

#include "ohacp/ohacp_control.h"
#include "ohacp/ohacp_result.h"
#include "ohacp/ohacp_wire.h"

void ohacp_auth_ctx(uint8_t ctx[25], uint8_t binding_id, const uint8_t nonce_c[8],
                    const uint8_t nonce_d[8], const uint8_t device_id[8])
{
    ctx[0] = binding_id;
    memcpy(ctx + 1, nonce_c, OHACP_NONCE_LEN);
    memcpy(ctx + 9, nonce_d, OHACP_NONCE_LEN);
    memcpy(ctx + 17, device_id, OHACP_DEVICE_ID_LEN);
}

static void labelled_cmac(const ohacp_aes128_t *aes, const char *label, const uint8_t ctx[25],
                          uint8_t out[16])
{
    ohacp_cmac_t c;
    ohacp_cmac_init(&c, aes);
    ohacp_cmac_update(&c, label, 7);
    ohacp_cmac_update(&c, ctx, OHACP_AUTH_CTX_LEN);
    ohacp_cmac_final(&c, out);
}

void ohacp_auth_derive(const uint8_t key[16], const uint8_t ctx[25], uint8_t mac_d[8],
                       uint8_t mac_c[8], uint8_t sk[16])
{
    ohacp_aes128_t aes;
    uint8_t full[16];
    ohacp_aes128_init(&aes, key);
    if (mac_d != NULL) {
        labelled_cmac(&aes, "OHACP-D", ctx, full);
        memcpy(mac_d, full, OHACP_AUTH_MAC_LEN);
    }
    if (mac_c != NULL) {
        labelled_cmac(&aes, "OHACP-C", ctx, full);
        memcpy(mac_c, full, OHACP_AUTH_MAC_LEN);
    }
    if (sk != NULL) {
        labelled_cmac(&aes, "OHACP-S", ctx, sk);
    }
    memset(&aes, 0, sizeof aes);
    memset(full, 0, sizeof full);
}

int ohacp_req_counter(uint32_t last, uint16_t seq, uint32_t *full)
{
    uint32_t ahead = (uint16_t)(seq - (uint16_t)(last & 0xFFFFu));
    if (ahead == 0u || ahead > OHACP_REQ_WINDOW) {
        return OHACP_E_AUTH;
    }
    *full = last + ahead;
    return OHACP_OK;
}

void ohacp_req_tag(const ohacp_aes128_t *sk, uint32_t counter, const uint8_t *msg, size_t len,
                   uint8_t tag[4])
{
    ohacp_cmac_t c;
    uint8_t ctr[4], full[16];
    ohacp_put_u32(ctr, counter);
    ohacp_cmac_init(&c, sk);
    ohacp_cmac_update(&c, "OHACP-R", 7);
    ohacp_cmac_update(&c, ctr, sizeof ctr);
    ohacp_cmac_update(&c, msg, len);
    ohacp_cmac_final(&c, full);
    memcpy(tag, full, OHACP_REQ_TAG_LEN);
}

int ohacp_req_verify(const ohacp_aes128_t *sk, uint32_t *last, const uint8_t *msg, size_t len)
{
    uint32_t full;
    uint8_t tag[4];
    if (len < OHACP_REQ_HDR_LEN + OHACP_REQ_TAG_LEN) {
        return OHACP_E_MALFORMED;
    }
    if (ohacp_req_counter(*last, ohacp_get_u16(msg + 2), &full) != OHACP_OK) {
        return OHACP_E_AUTH;
    }
    ohacp_req_tag(sk, full, msg, len - OHACP_REQ_TAG_LEN, tag);
    if (!ohacp_ct_equal(tag, msg + len - OHACP_REQ_TAG_LEN, OHACP_REQ_TAG_LEN)) {
        return OHACP_E_AUTH;
    }
    *last = full;
    return OHACP_OK;
}

static void ctr(const ohacp_aes128_t *sk, uint32_t recording_id, uint8_t track, uint8_t domain,
                uint32_t seq, uint8_t *frame, size_t len)
{
    uint8_t blk[16], ks[16];
    uint16_t i = 0;
    size_t off = 0, n, j;
    memset(blk, 0, sizeof blk);
    ohacp_put_u32(blk, recording_id);
    blk[4] = track;
    blk[5] = domain;
    ohacp_put_u32(blk + 6, seq);
    while (off < len) {
        ohacp_put_u16(blk + 14, i);
        ohacp_aes128_encrypt(sk, blk, ks);
        n = len - off < 16u ? len - off : 16u;
        for (j = 0; j < n; j++) {
            frame[off + j] ^= ks[j];
        }
        off += n;
        i++;
    }
}

void ohacp_audio_crypt(const ohacp_aes128_t *sk, uint32_t recording_id, uint8_t track,
                       uint32_t seq, uint8_t *frame, size_t len)
{
    ctr(sk, recording_id, track, 0x01u, seq, frame, len);
}

void ohacp_number_crypt(const ohacp_aes128_t *sk, uint32_t recording_id, uint8_t *number, size_t len)
{
    ctr(sk, recording_id, 0, 0x02u, 0, number, len);
}
