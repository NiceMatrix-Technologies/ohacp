/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* The devices of the computer. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "oad_json.h"
#include "oad_sound_priv.h"

#define ID_CHARS (2u * sizeof(ma_device_id) + 1u)

static ma_context context;
static int have_context, pretend;

void oad_sound_pretend(void)
{
    pretend = 1;
}

int oad_sound_ready(void)
{
    const ma_backend none = ma_backend_null;
    if (!have_context) {
        have_context = ma_context_init(pretend ? &none : NULL, pretend ? 1u : 0u, NULL, &context) == MA_SUCCESS;
    }
    return have_context;
}

ma_context *oad_sound_context(void)
{
    return &context;
}

static void id_text(const ma_device_id *id, char out[ID_CHARS])
{
    const uint8_t *b = (const uint8_t *)id;
    size_t i, n = sizeof *id;
    while (n > 1u && b[n - 1u] == 0u) { /* mostly empty */
        n--;
    }
    for (i = 0; i < n; i++) {
        (void)snprintf(out + 2u * i, 3u, "%02x", b[i]);
    }
}

static void list(oad_json_t *j, const char *key, ma_device_type type, const ma_device_info *info, uint32_t n)
{
    uint32_t i, k;
    oad_json_open(j, key, '[');
    for (i = 0; i < n; i++) {
        ma_device_info more;
        char id[ID_CHARS];
        uint32_t channels = 0;
        if (ma_context_get_device_info(&context, type, &info[i].id, &more) != MA_SUCCESS) {
            continue; /* it is listed and yet cannot be used */
        }
        for (k = 0; k < more.nativeDataFormatCount; k++) {
            channels = more.nativeDataFormats[k].channels > channels ? more.nativeDataFormats[k].channels : channels;
        }
        id_text(&info[i].id, id);
        oad_json_open(j, NULL, '{');
        oad_json_str(j, "id", id);
        oad_json_str(j, "name", info[i].name);
        oad_json_num(j, "channels", channels > 0u ? channels : 1u);
        oad_json_word(j, "standard", info[i].isDefault ? "true" : "false");
        oad_json_close(j, '}');
    }
    oad_json_close(j, ']');
}

char *oad_sound_devices(void)
{
    ma_device_info *in = NULL, *out = NULL;
    ma_uint32 nin = 0, nout = 0;
    oad_json_t j = {0};
    if (oad_sound_ready() && ma_context_get_devices(&context, &out, &nout, &in, &nin) != MA_SUCCESS) {
        nin = nout = 0;
    }
    oad_json_open(&j, NULL, '{');
    oad_json_word(&j, "ok", "true");
    list(&j, "inputs", ma_device_type_capture, in, nin);
    list(&j, "outputs", ma_device_type_playback, out, nout);
    oad_json_close(&j, '}');
    return oad_json_done(&j);
}

const ma_device_id *oad_sound_id(const char *text, ma_device_id *id)
{
    uint8_t *b = (uint8_t *)id;
    size_t i;
    memset(id, 0, sizeof *id);
    if (*text == '\0') {
        return NULL;
    }
    for (i = 0; i < sizeof *id && text[2u * i] != '\0' && text[2u * i + 1u] != '\0'; i++) {
        char pair[3] = {0};
        memcpy(pair, text + 2u * i, 2u);
        b[i] = (uint8_t)strtoul(pair, NULL, 16);
    }
    return id;
}

int32_t oad_sound_code(ma_result r)
{
    return r == MA_SUCCESS ? 0 : r == MA_ACCESS_DENIED ? OAD_SOUND_ERR_DENIED : OAD_SOUND_ERR_DEVICE;
}

int32_t oad_sound_start(ma_device *device)
{
    int32_t rc = oad_sound_code(ma_device_start(device));
    if (rc != 0) {
        ma_device_uninit(device);
    }
    return rc;
}
