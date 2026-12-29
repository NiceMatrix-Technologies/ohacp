/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Fuzz target: every parser that reads a complete message from an untrusted peer. */
#include <stddef.h>
#include <stdint.h>

#include "ohacp/ohacp_audio.h"
#include "ohacp/ohacp_auth.h"
#include "ohacp/ohacp_control.h"
#include "ohacp/ohacp_msg_caps.h"
#include "ohacp/ohacp_tlv.h"
#include "ohacp/ohacp_msg_storage.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void walk_tlvs(const uint8_t *p, size_t len)
{
    static const uint8_t known[] = {1, 2, 3, 7, 32};
    ohacp_tlv_iter_t it;
    ohacp_tlv_t t;
    uint8_t bad;
    ohacp_tlv_iter_init(&it, p, len);
    while (ohacp_tlv_next(&it, &t) == 1) {
        (void)t;
    }
    (void)ohacp_tlv_scan(p, len, known, sizeof known, &bad);
    (void)ohacp_tlv_find(p, len, 7, &t);
}

static void walk_audio(const ohacp_audio_msg_t *m, uint16_t frame_bytes)
{
    ohacp_frame_iter_t it;
    ohacp_position_t pos;
    const uint8_t *f;
    size_t flen;
    uint16_t count;
    uint64_t anchor;
    ohacp_frame_iter_init(&it, m, frame_bytes);
    while (ohacp_frame_next(&it, &f, &flen) == 1) {
        (void)f;
    }
    (void)ohacp_audio_count(m, &count);
    (void)ohacp_audio_position(m, &pos);
    (void)ohacp_audio_anchor(m, &anchor);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static const uint8_t key[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    ohacp_aes128_t sk;
    ohacp_req_t q;
    ohacp_rsp_t r;
    ohacp_evt_t e;
    ohacp_audio_msg_t m;
    uint32_t last = 0;
    uint16_t frame_bytes;

    if (size < 1u) {
        return 0;
    }
    frame_bytes = (uint16_t)(data[0] & 0x3Fu); /* 0 = variable-length frames */
    data++;
    size--;

    if (ohacp_req_parse(data, size, &q) == 0) {
        walk_tlvs(q.body, q.body_len);
        if (q.session != 0u) {
            ohacp_aes128_init(&sk, key);
            (void)ohacp_req_verify(&sk, &last, data, size);
        }
    }
    if (ohacp_rsp_parse(data, size, &r) == 0) {
        ohacp_caps_t caps;
        walk_tlvs(r.body, r.body_len);
        ohacp_caps_init(&caps);
        (void)ohacp_caps_read_page(r.body, r.body_len, &caps);
        {
            uint8_t offers[64];
            uint16_t used = 0;
            (void)ohacp_caps_read_settings(r.body, r.body_len, offers, sizeof offers, &used);
            (void)ohacp_caps_read_settings(r.body, r.body_len, offers, sizeof offers, &used);
        }
    }
    if (ohacp_evt_parse(data, size, &e) == 0) {
        walk_tlvs(e.body, e.body_len);
    }
    if (ohacp_audio_parse_live(data, size, &m) == 0) {
        walk_audio(&m, frame_bytes);
    }
    if (ohacp_audio_parse_bulk(data, size, &m) == 0) {
        walk_audio(&m, frame_bytes);
    }
    {
        static ohacp_info_rsp_t info;
        ohacp_fetch_req_t f;
        ohacp_storage_state_t st;
        (void)ohacp_info_rsp_read(data, size, &info);
        (void)ohacp_fetch_req_read(data, size, &f);
        (void)ohacp_storage_state_read(data, size, &st);
    }
    return 0;
}
