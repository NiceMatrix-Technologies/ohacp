/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* OpenANC parameters as bytes (ohacp_anc_block.h), little endian. */
#include <string.h>

#include "ohacp/ohacp_anc_block.h"

static uint8_t *put(uint8_t *p, uint32_t v, unsigned bytes)
{
    while (bytes-- > 0u) {
        *p++ = (uint8_t)v;
        v >>= 8;
    }
    return p;
}

static uint8_t *put_sections(uint8_t *out, const ohacp_biquad_t *c, uint8_t n)
{
    uint8_t i;
    for (i = 0; i < n; i++) {
        out = put(out, (uint32_t)c[i].b0, 4);
        out = put(out, (uint32_t)c[i].b1, 4);
        out = put(out, (uint32_t)c[i].b2, 4);
        out = put(out, (uint32_t)c[i].a1, 4);
        out = put(out, (uint32_t)c[i].a2, 4);
    }
    return out;
}

size_t ohacp_anc_block_write(const ohacp_anc_block_hdr_t *h, const ohacp_anc_params_t *p,
                             uint8_t out[OHACP_ANC_BLOCK_MAX])
{
    uint8_t *w = out;
    if (p->nff > OHACP_ANC_BIQUADS || p->nfb > OHACP_ANC_BIQUADS || p->nmus > OHACP_ANC_BIQUADS) {
        return 0;
    }
    w = put(w, h->design, 4);
    *w++ = h->listen;
    *w++ = h->level;
    w = put(w, (uint16_t)p->out_limit, 2);
    w = put(w, (uint16_t)p->ff_gain, 2);
    w = put(w, (uint16_t)p->fb_gain, 2);
    *w++ = p->nff;
    *w++ = p->nfb;
    *w++ = p->nmus;
    *w++ = 0;
    w = put_sections(w, p->ff, p->nff);
    w = put_sections(w, p->fb, p->nfb);
    w = put_sections(w, p->mus, p->nmus);
    return (size_t)(w - out);
}

static uint32_t get(const uint8_t *p, unsigned bytes)
{
    uint32_t v = 0;
    while (bytes-- > 0u) {
        v = (v << 8) | p[bytes];
    }
    return v;
}

static int32_t get_i32(const uint8_t *p)
{
    uint32_t v = get(p, 4);
    int32_t s;
    memcpy(&s, &v, sizeof s);
    return s;
}

static int16_t get_i16(const uint8_t *p)
{
    uint16_t v = (uint16_t)get(p, 2);
    int16_t s;
    memcpy(&s, &v, sizeof s);
    return s;
}

static const uint8_t *get_sections(const uint8_t *in, ohacp_biquad_t *c, uint8_t n)
{
    uint8_t i;
    for (i = 0; i < n; i++, in += 20) {
        c[i].b0 = get_i32(in);
        c[i].b1 = get_i32(in + 4);
        c[i].b2 = get_i32(in + 8);
        c[i].a1 = get_i32(in + 12);
        c[i].a2 = get_i32(in + 16);
    }
    return in;
}

int ohacp_anc_block_read(const uint8_t *in, size_t len, ohacp_anc_block_hdr_t *h, ohacp_anc_params_t *p)
{
    memset(p, 0, sizeof *p);
    if (len < OHACP_ANC_BLOCK_HDR || in[12] > OHACP_ANC_BIQUADS || in[13] > OHACP_ANC_BIQUADS ||
        in[14] > OHACP_ANC_BIQUADS ||
        len != OHACP_ANC_BLOCK_HDR + 20u * ((size_t)in[12] + in[13] + in[14])) {
        return -1;
    }
    h->design = get(in, 4);
    h->listen = in[4];
    h->level = in[5];
    p->out_limit = get_i16(in + 6);
    p->ff_gain = get_i16(in + 8);
    p->fb_gain = get_i16(in + 10);
    p->nff = in[12];
    p->nfb = in[13];
    p->nmus = in[14];
    in = get_sections(in + OHACP_ANC_BLOCK_HDR, p->ff, p->nff);
    in = get_sections(in, p->fb, p->nfb);
    (void)get_sections(in, p->mus, p->nmus);
    return 0;
}
