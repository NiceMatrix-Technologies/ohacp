/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* GET_CAPABILITIES pages (spec 3.5): round trip, paging, LINK_BUDGET, malformed input. */
#include <string.h>

#include "ohacp/ohacp_msg_caps.h"
#include "ohacp/ohacp_registry.h"
#include "ohacp/ohacp_result.h"
#include "ohacp/ohacp_tlv.h"
#include "ohacp_test.h"

static void sample(ohacp_caps_t *c)
{
    ohacp_caps_init(c);
    strcpy(c->brand, "D\303\251mo Audio");
    strcpy(c->model, "Demo TWS");
    strcpy(c->fw_version, "1.2.3");
    strcpy(c->chip, "SIM");
    c->vendor_id = 0x1234u;
    c->ncodecs = 2;
    c->codecs[0].codec = OHACP_CODEC_IMA_ADPCM;
    c->codecs[0].rates = (1u << OHACP_RATE_8000) | (1u << OHACP_RATE_16000);
    c->codecs[0].layouts = (1u << OHACP_LAYOUT_MIX) | (1u << OHACP_LAYOUT_DUAL);
    c->codecs[0].durations = 1u << OHACP_DUR_20MS;
    c->codecs[1].codec = OHACP_CODEC_OPUS;
    c->codecs[1].rates = 1u << OHACP_RATE_16000;
    c->codecs[1].layouts = 1u << OHACP_LAYOUT_DUAL;
    c->codecs[1].durations = 1u << OHACP_DUR_20MS;
    c->codecs[1].min_kbps = 12;
    c->codecs[1].max_kbps = 24;
    c->has_buffer = 1;
    c->ram_bytes = 4096;
    c->spool_bytes = 16384;
    c->has_link_budget = 1;
    c->call_kbps = 140;
    c->idle_kbps = 600;
    c->bind_slots = 2;
    c->tier = 1;
}

int main(void)
{
    ohacp_caps_t in, out;
    uint8_t buf[256];
    ohacp_wr_t w;
    ohacp_stream_config_t cfg;

    /* Round trip. */
    sample(&in);
    ohacp_wr_init(&w, buf, sizeof buf);
    ohacp_caps_write_page(&w, 0, 0, &in);
    CHECK(!w.err);
    ohacp_caps_init(&out);
    CHECK(ohacp_caps_read_page(buf, w.pos, &out) == OHACP_OK);
    CHECK(strcmp(out.model, "Demo TWS") == 0 && strcmp(out.chip, "SIM") == 0);
    CHECK(strcmp(out.brand, "D\303\251mo Audio") == 0);
    CHECK(out.vendor_id == 0x1234u && out.ncodecs == 2 && out.codecs[1].max_kbps == 24);
    CHECK(out.has_buffer && out.spool_bytes == 16384u);
    CHECK(out.has_link_budget && out.call_kbps == 140u && out.idle_kbps == 600u);
    CHECK(out.bind_slots == 2 && out.tier == 1 && out.more == 0 && !out.has_sdk_version);

    /* Support checks. */
    cfg = (ohacp_stream_config_t){OHACP_LAYOUT_DUAL, OHACP_CODEC_IMA_ADPCM, OHACP_RATE_16000,
                                  OHACP_DUR_20MS, 0};
    CHECK(ohacp_caps_supports(&out, &cfg));
    cfg.duration = OHACP_DUR_10MS;
    CHECK(!ohacp_caps_supports(&out, &cfg));
    cfg = (ohacp_stream_config_t){OHACP_LAYOUT_DUAL, OHACP_CODEC_OPUS, OHACP_RATE_16000,
                                  OHACP_DUR_20MS, 16};
    CHECK(ohacp_caps_supports(&out, &cfg));
    cfg.kbps = 32;
    CHECK(!ohacp_caps_supports(&out, &cfg));
    cfg.kbps = 16;
    cfg.layout = OHACP_LAYOUT_MIX;
    CHECK(!ohacp_caps_supports(&out, &cfg));
    cfg.codec = OHACP_CODEC_MSBC;
    CHECK(!ohacp_caps_supports(&out, &cfg) && ohacp_caps_codec(&out, OHACP_CODEC_MSBC) == NULL);

    /* Paging merges into one structure; absent LINK_BUDGET stays absent. */
    {
        static const uint8_t p0[] = {0x00, 0x01, OHACP_TLV_MODEL, 2, 'A', 'B'};
        static const uint8_t p1[] = {0x01, 0x00, OHACP_TLV_BIND_SLOTS, 1, 3};
        ohacp_caps_init(&out);
        CHECK(ohacp_caps_read_page(p0, sizeof p0, &out) == OHACP_OK && out.more == 1);
        CHECK(ohacp_caps_read_page(p1, sizeof p1, &out) == OHACP_OK && out.more == 0);
        CHECK(strcmp(out.model, "AB") == 0 && out.bind_slots == 3 && out.last_page == 1);
        CHECK(out.brand[0] == 0); /* earphones made before BRAND */
        CHECK(!out.has_link_budget && out.tier == OHACP_TIER_NONE && out.vendor_id == 0xFFFFu);
    }

    /* Longer fixed-size value: extra bytes ignored (spec 3.2). */
    {
        static const uint8_t p[] = {0, 0, OHACP_TLV_LINK_BUDGET, 6, 0x40, 0x00, 0x00, 0x01, 9, 9};
        ohacp_caps_init(&out);
        CHECK(ohacp_caps_read_page(p, sizeof p, &out) == OHACP_OK);
        CHECK(out.call_kbps == 64u && out.idle_kbps == 256u);
    }
    /* Short fixed-size value: malformed. */
    {
        static const uint8_t p[] = {0, 0, OHACP_TLV_LINK_BUDGET, 3, 0x40, 0x00, 0x00};
        ohacp_caps_init(&out);
        CHECK(ohacp_caps_read_page(p, sizeof p, &out) == OHACP_E_MALFORMED);
    }
    /* Unknown TLV: skipped if not critical, message rejected if critical. */
    {
        static const uint8_t skip[] = {0, 0, 0x50, 1, 7, OHACP_TLV_TIER, 1, 2};
        static const uint8_t crit[] = {0, 0, 0xD0, 1, 7};
        ohacp_caps_init(&out);
        CHECK(ohacp_caps_read_page(skip, sizeof skip, &out) == OHACP_OK && out.tier == 2);
        CHECK(ohacp_caps_read_page(crit, sizeof crit, &out) == OHACP_E_UNSUPPORTED);
    }
    /* Truncated input. */
    {
        static const uint8_t p[] = {0, 0, OHACP_TLV_MODEL, 5, 'A'};
        ohacp_caps_init(&out);
        CHECK(ohacp_caps_read_page(p, 1, &out) == OHACP_E_MALFORMED);
        CHECK(ohacp_caps_read_page(p, sizeof p, &out) == OHACP_E_MALFORMED);
    }
    /* More than OHACP_CODEC_CAPS_MAX codec entries: extras ignored. */
    {
        uint8_t i;
        ohacp_wr_init(&w, buf, sizeof buf);
        ohacp_wr_u8(&w, 0);
        ohacp_wr_u8(&w, 0);
        for (i = 0; i < OHACP_CODEC_CAPS_MAX + 2u; i++) {
            uint8_t v[OHACP_CODEC_CAP_LEN] = {OHACP_CODEC_PCM, 1, 1, 1, 0, 0, 0};
            ohacp_tlv_put(&w, OHACP_TLV_CODEC_CAP, 0, v, sizeof v);
        }
        ohacp_caps_init(&out);
        CHECK(ohacp_caps_read_page(buf, w.pos, &out) == OHACP_OK);
        CHECK(out.ncodecs == OHACP_CODEC_CAPS_MAX);
    }
    /* Long strings are truncated to OHACP_CAPS_STR_MAX. */
    {
        uint8_t v[40];
        memset(v, 'x', sizeof v);
        ohacp_wr_init(&w, buf, sizeof buf);
        ohacp_wr_u8(&w, 0);
        ohacp_wr_u8(&w, 0);
        ohacp_tlv_put(&w, OHACP_TLV_CHIP, 0, v, sizeof v);
        ohacp_caps_init(&out);
        CHECK(ohacp_caps_read_page(buf, w.pos, &out) == OHACP_OK);
        CHECK(strlen(out.chip) == OHACP_CAPS_STR_MAX);
    }

    return ohacp_test_report("proto_caps");
}
