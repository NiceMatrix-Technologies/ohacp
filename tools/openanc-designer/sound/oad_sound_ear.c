/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* The microphone. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "oad_os.h"
#include "oad_sound_priv.h"

#define MOST (120u * OAD_SOUND_RATE) /* what can be kept */

static struct {
    ma_device device;
    int open;
    uint32_t channel;
    ma_mutex lock;      /* the values below */
    double power, peak;
    uint32_t heard;
    float *kept;        /* MOST samples, NULL until it is needed */
    uint32_t count;
    int keeping, lost;
} ear;

static void on_heard(ma_device *device, void *out, const void *in, ma_uint32 frames)
{
    const float *x = (const float *)in;
    ma_uint32 i;
    (void)out;
    ma_mutex_lock(&ear.lock);
    for (i = 0; i < frames; i++) {
        float v = x[i * device->capture.channels + ear.channel];
        ear.power += (double)v * v;
        ear.peak = fabs(v) > ear.peak ? fabs(v) : ear.peak;
        if (ear.keeping && ear.count < MOST) {
            ear.kept[ear.count++] = v;
        }
    }
    ear.heard += frames;
    ma_mutex_unlock(&ear.lock);
}

static void on_ear_event(const ma_device_notification *n)
{
    if (n->type == ma_device_notification_type_stopped) {
        ma_mutex_lock(&ear.lock);
        ear.lost = 1;
        ma_mutex_unlock(&ear.lock);
    }
}

int32_t oad_sound_listen(const char *id, int32_t channel)
{
    ma_device_config c = ma_device_config_init(ma_device_type_capture);
    ma_device_id device;
    int32_t rc;
    oad_sound_deafen();
    if (!oad_sound_ready() || channel < 0) {
        return OAD_SOUND_ERR_DEVICE;
    }
    if (ma_mutex_init(&ear.lock) != MA_SUCCESS) {
        return OAD_SOUND_ERR_MEMORY;
    }
    c.capture.pDeviceID = oad_sound_id(id, &device);
    c.capture.format = ma_format_f32;
    c.capture.channels = 0; /* all it has: mixing them down would change the level */
    c.sampleRate = OAD_SOUND_RATE;
    c.dataCallback = on_heard;
    c.notificationCallback = on_ear_event;
    ear.power = ear.peak = 0.0;
    ear.heard = ear.count = 0;
    ear.keeping = ear.lost = 0;
    rc = oad_sound_code(ma_device_init(oad_sound_context(), &c, &ear.device));
    if (rc == 0) {
        ear.channel = (uint32_t)channel < ear.device.capture.channels ? (uint32_t)channel : 0u;
        rc = oad_sound_start(&ear.device);
    }
    if (rc != 0) {
        ma_mutex_uninit(&ear.lock);
        return rc;
    }
    ear.open = 1;
    return 0;
}

int32_t oad_sound_meter(double *power, double *peak)
{
    int lost;
    if (!ear.open) {
        return OAD_SOUND_ERR_DEVICE;
    }
    ma_mutex_lock(&ear.lock);
    *power = ear.heard > 0u ? ear.power / ear.heard : 0.0;
    *peak = ear.peak;
    ear.power = ear.peak = 0.0;
    ear.heard = 0;
    lost = ear.lost;
    ma_mutex_unlock(&ear.lock);
    return lost ? OAD_SOUND_ERR_LOST : 0;
}

int32_t oad_sound_keep(void)
{
    if (!ear.open) {
        return OAD_SOUND_ERR_DEVICE;
    }
    if (ear.kept == NULL && (ear.kept = (float *)malloc(MOST * sizeof *ear.kept)) == NULL) {
        return OAD_SOUND_ERR_MEMORY;
    }
    ma_mutex_lock(&ear.lock);
    ear.count = 0;
    ear.keeping = 1;
    ma_mutex_unlock(&ear.lock);
    return 0;
}

static void put(uint8_t **p, uint32_t v, unsigned bytes)
{
    for (; bytes > 0u; bytes--, v >>= 8) {
        *(*p)++ = (uint8_t)v;
    }
}

static int write_wav(const char *path, const float *x, uint32_t n)
{
    uint8_t head[44], *p = head;
    FILE *fp = oad_fopen(path, "wb");
    int ok;
    if (fp == NULL) {
        return 0;
    }
    memcpy(p, "RIFF", 4);
    p += 4;
    put(&p, 36u + 4u * n, 4u);
    memcpy(p, "WAVEfmt ", 8);
    p += 8;
    put(&p, 16u, 4u);
    put(&p, 3u, 2u); /* floating point */
    put(&p, 1u, 2u);
    put(&p, OAD_SOUND_RATE, 4u);
    put(&p, 4u * OAD_SOUND_RATE, 4u);
    put(&p, 4u, 2u);
    put(&p, 32u, 2u);
    memcpy(p, "data", 4);
    p += 4;
    put(&p, 4u * n, 4u);
    ok = fwrite(head, 1u, sizeof head, fp) == sizeof head && fwrite(x, sizeof *x, n, fp) == n; /* little endian */
    return fclose(fp) == 0 && ok;
}

int32_t oad_sound_save(const char *wav, int32_t trim_ms)
{
    const uint32_t cut = trim_ms > 0 ? (uint32_t)trim_ms * (OAD_SOUND_RATE / 1000u) : 0u;
    int lost;
    if (!ear.open || ear.kept == NULL) {
        return OAD_SOUND_ERR_DEVICE;
    }
    ma_mutex_lock(&ear.lock);
    ear.keeping = 0;
    lost = ear.lost;
    ma_mutex_unlock(&ear.lock);
    if (lost) {
        return OAD_SOUND_ERR_LOST; /* a recording with a hole in it is none */
    }
    if (ear.count <= 2u * cut) {
        return OAD_SOUND_ERR_LOST; /* it does not deliver */
    }
    return write_wav(wav, ear.kept + cut, ear.count - 2u * cut) ? 0 : OAD_SOUND_ERR_FILE;
}

void oad_sound_deafen(void)
{
    if (ear.open) {
        ma_device_uninit(&ear.device);
        ma_mutex_uninit(&ear.lock);
        ear.open = 0;
    }
    free(ear.kept);
    ear.kept = NULL;
}
