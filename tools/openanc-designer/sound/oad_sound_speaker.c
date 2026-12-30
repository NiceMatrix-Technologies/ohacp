/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* The loudspeaker. */
#include <stdlib.h>
#include <string.h>

#include "oad_sound_priv.h"

static struct {
    ma_device device;
    int open;
    int16_t *samples;
    uint32_t count, at;
    ma_mutex lock;
    int lost;
} speaker;

static void on_play(ma_device *device, void *out, const void *in, ma_uint32 frames)
{
    int16_t *o = (int16_t *)out;
    const uint32_t channels = device->playback.channels;
    ma_uint32 i, c;
    (void)in;
    for (i = 0; i < frames; i++) {
        for (c = 0; c < channels; c++) {
            o[i * channels + c] = speaker.samples[speaker.at];
        }
        speaker.at = speaker.at + 1u < speaker.count ? speaker.at + 1u : 0u;
    }
}

static void on_speaker_event(const ma_device_notification *n)
{
    if (n->type == ma_device_notification_type_stopped) {
        ma_mutex_lock(&speaker.lock);
        speaker.lost = 1;
        ma_mutex_unlock(&speaker.lock);
    }
}

int32_t oad_sound_play(const char *id, const int16_t *samples, int32_t count)
{
    ma_device_config c = ma_device_config_init(ma_device_type_playback);
    ma_device_id device;
    int32_t rc;
    oad_sound_silence();
    if (!oad_sound_ready() || count <= 0) {
        return OAD_SOUND_ERR_DEVICE;
    }
    speaker.samples = (int16_t *)malloc((size_t)count * sizeof *samples);
    if (speaker.samples == NULL || ma_mutex_init(&speaker.lock) != MA_SUCCESS) {
        free(speaker.samples);
        speaker.samples = NULL;
        return OAD_SOUND_ERR_MEMORY;
    }
    memcpy(speaker.samples, samples, (size_t)count * sizeof *samples);
    speaker.count = (uint32_t)count;
    speaker.at = 0;
    speaker.lost = 0;
    c.playback.pDeviceID = oad_sound_id(id, &device);
    c.playback.format = ma_format_s16;
    c.playback.channels = 0;
    c.sampleRate = OAD_SOUND_RATE;
    c.dataCallback = on_play;
    c.notificationCallback = on_speaker_event;
    rc = oad_sound_code(ma_device_init(oad_sound_context(), &c, &speaker.device));
    rc = rc == 0 ? oad_sound_start(&speaker.device) : rc;
    if (rc != 0) {
        ma_mutex_uninit(&speaker.lock);
        free(speaker.samples);
        speaker.samples = NULL;
        return rc;
    }
    speaker.open = 1;
    return 0;
}

int32_t oad_sound_playing(void)
{
    int lost;
    if (!speaker.open) {
        return OAD_SOUND_ERR_DEVICE;
    }
    ma_mutex_lock(&speaker.lock);
    lost = speaker.lost;
    ma_mutex_unlock(&speaker.lock);
    return lost ? OAD_SOUND_ERR_LOST : 0;
}

void oad_sound_silence(void)
{
    if (speaker.open) {
        ma_device_uninit(&speaker.device);
        ma_mutex_uninit(&speaker.lock);
        speaker.open = 0;
    }
    free(speaker.samples);
    speaker.samples = NULL;
}
