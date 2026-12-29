/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* AES-128 against FIPS-197 C.1 and AES-CMAC against all RFC 4493 examples. */
#include <string.h>

#include "ohacp/ohacp_crypto.h"
#include "ohacp_test.h"

static const char *const RFC4493_MSG =
    "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51"
    "30c81c46a35ce411e5fbc1191a0a52eff69f2445df4f9b17ad2b417be66c3710";

static void cmac_case(const ohacp_aes128_t *aes, size_t len, const char *want_hex)
{
    uint8_t msg[64], want[16], mac[16];
    ohacp_cmac_t c;
    size_t i;
    ohacp_test_hex(RFC4493_MSG, msg, sizeof msg);
    ohacp_test_hex(want_hex, want, sizeof want);

    ohacp_cmac_init(&c, aes);
    ohacp_cmac_update(&c, msg, len);
    ohacp_cmac_final(&c, mac);
    CHECK_MEM(mac, 16, want, 16);

    /* Same result when fed byte by byte (incremental API). */
    ohacp_cmac_init(&c, aes);
    for (i = 0; i < len; i++) {
        ohacp_cmac_update(&c, msg + i, 1);
    }
    ohacp_cmac_final(&c, mac);
    CHECK_MEM(mac, 16, want, 16);
}

int main(void)
{
    ohacp_aes128_t aes;
    uint8_t key[16], pt[16], ct[16], want[16];

    ohacp_test_hex("000102030405060708090a0b0c0d0e0f", key, sizeof key);
    ohacp_test_hex("00112233445566778899aabbccddeeff", pt, sizeof pt);
    ohacp_test_hex("69c4e0d86a7b0430d8cdb78070b4c55a", want, sizeof want);
    ohacp_aes128_init(&aes, key);
    ohacp_aes128_encrypt(&aes, pt, ct);
    CHECK_MEM(ct, 16, want, 16);

    ohacp_test_hex("2b7e151628aed2a6abf7158809cf4f3c", key, sizeof key);
    ohacp_aes128_init(&aes, key);
    cmac_case(&aes, 0, "bb1d6929e95937287fa37d129b756746");
    cmac_case(&aes, 16, "070a16b46b4d4144f79bdd9dd04a287c");
    cmac_case(&aes, 40, "dfa66747de9ae63030ca32611497c827");
    cmac_case(&aes, 64, "51f0bebf7e3b9d92fc49741779363cfe");

    CHECK(ohacp_ct_equal(want, want, 16));
    memcpy(pt, want, 16);
    pt[15] ^= 1u;
    CHECK(!ohacp_ct_equal(want, pt, 16));
    return ohacp_test_report("crypto");
}
