/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* Shared by the microphone and the loudspeaker. */
#ifndef OAD_SOUND_PRIV_H
#define OAD_SOUND_PRIV_H

#include "oad_miniaudio.h"
#include "oad_sound.h"

#define OAD_SOUND_RATE 48000u

/* 1 when the sound system of the computer can be used. */
int oad_sound_ready(void);
ma_context *oad_sound_context(void);
/* The device of a text from oad_sound_devices() in *id; NULL for "", the standard one. */
const ma_device_id *oad_sound_id(const char *text, ma_device_id *id);
int32_t oad_sound_code(ma_result r);
/* Ends a device that was made when it does not start. */
int32_t oad_sound_start(ma_device *device);

#endif /* OAD_SOUND_PRIV_H */
