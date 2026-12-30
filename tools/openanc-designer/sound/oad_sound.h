/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Sound cards for the desktop app: plays the noise on a loudspeaker and records the microphone of an ear
 * simulator, 48 kHz. The two may be different devices: only levels are compared (ADR-0014), so they need no
 * common clock. Called from one thread; the sound runs on threads of the library.
 *
 * Results: 0, or one of the codes below. Device names (id) are those of oad_sound_devices(); "" is the
 * standard device of the system.
 */
#ifndef OAD_SOUND_H
#define OAD_SOUND_H

#include <stdint.h>

#include "oad_app.h"

#define OAD_SOUND_ERR_DEVICE (-1) /* not there, or it does not start */
#define OAD_SOUND_ERR_DENIED (-2) /* the system does not let the app use microphones */
#define OAD_SOUND_ERR_LOST   (-3) /* it was unplugged */
#define OAD_SOUND_ERR_MEMORY (-4)
#define OAD_SOUND_ERR_FILE   (-5)

/* {"ok": true, "inputs": [{"id", "name", "channels", "standard"}], "outputs": [...]}; oad_app_free() it.
 * Looks for the devices that are there now. */
OAD_APP_API char *oad_sound_devices(void);

/* Starts to listen to one channel (from 0) of an input; one at a time. */
OAD_APP_API int32_t oad_sound_listen(const char *id, int32_t channel);
/* Mean square and largest sample (1 = full scale) since the last call. 0 while it runs. */
OAD_APP_API int32_t oad_sound_meter(double *power, double *peak);
/* Keeps what is heard from now on; what was kept before is dropped. At most two minutes. */
OAD_APP_API int32_t oad_sound_keep(void);
/* Stops keeping and writes it as a WAV file with one channel, 32 bit float, without trim_ms at both ends: what
 * begins and ends with it does so on another clock. */
OAD_APP_API int32_t oad_sound_save(const char *wav, int32_t trim_ms);
OAD_APP_API void oad_sound_deafen(void);

/* Plays samples (one channel, copied) on all channels of an output, again and again, until told to stop. */
OAD_APP_API int32_t oad_sound_play(const char *id, const int16_t *samples, int32_t count);
/* 0 while it plays. */
OAD_APP_API int32_t oad_sound_playing(void);
OAD_APP_API void oad_sound_silence(void);

/* Tests: devices that only keep time, instead of real ones. Before anything else. */
OAD_APP_API void oad_sound_pretend(void);

#endif /* OAD_SOUND_H */
