/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* The sound card module with devices that only keep time: what it hears is silence. */
#define _POSIX_C_SOURCE 200809L /* nanosleep() */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "oad_io.h"
#include "oad_sound.h"
#include "ohacp_test.h"

#define WAV "oad_test_sound.wav"

static void wait_ms(long ms)
{
    struct timespec t = {ms / 1000, ms % 1000 * 1000000L};
    while (nanosleep(&t, &t) != 0) {
    }
}

/* By hand, on a computer with sound: the standard loudspeaker, playing nothing. */
static int real(void)
{
    static const int16_t nothing[480];
    char *t = oad_sound_devices();
    CHECK(oad_sound_play("", nothing, 480) == 0);
    wait_ms(1000);
    CHECK(oad_sound_playing() == 0);
    oad_sound_silence();
    puts(t != NULL ? t : "no memory");
    oad_app_free(t);
    return ohacp_test_report("openanc-designer sound card, real devices");
}

int main(int argc, char **argv)
{
    static const int16_t noise[4] = {1, 2, 3, 4};
    char err[OAD_ERR_MAX], id[1024] = "", *t, *at;
    double power = -1.0, peak = -1.0, *x = NULL;
    uint32_t rate = 0;
    size_t n = 0;
    if (argc == 2 && strcmp(argv[1], "real") == 0) {
        return real();
    }
    oad_sound_pretend();
    CHECK(oad_sound_meter(&power, &peak) == OAD_SOUND_ERR_DEVICE && oad_sound_keep() == OAD_SOUND_ERR_DEVICE);
    CHECK(oad_sound_save(WAV, 0) == OAD_SOUND_ERR_DEVICE && oad_sound_playing() == OAD_SOUND_ERR_DEVICE);
    t = oad_sound_devices();
    CHECK(t != NULL && strstr(t, "\"ok\":true,\"inputs\":[{\"id\":\"") != NULL && strstr(t, "\"outputs\":[{") != NULL);
    if (t != NULL && (at = strstr(t, "\"id\":\"")) != NULL) {
        (void)snprintf(id, sizeof id, "%.*s", (int)strcspn(at + 6, "\""), at + 6);
    }
    oad_app_free(t);

    CHECK(oad_sound_play("", noise, 4) == 0 && oad_sound_playing() == 0);
    CHECK(oad_sound_listen(id, 99) == 0); /* a channel it does not have: the first */
    CHECK(oad_sound_save(WAV, 0) == OAD_SOUND_ERR_DEVICE); /* nothing was kept */
    CHECK(oad_sound_keep() == 0);
    wait_ms(500);
    CHECK(oad_sound_meter(&power, &peak) == 0 && power == 0.0 && peak == 0.0);
    CHECK(oad_sound_save(WAV, 50) == 0);
    CHECK(oad_wav_load_mono(WAV, &x, &n, &rate, err) == 0 && rate == 48000u);
    CHECK(n > 9600u && n < 72000u && (x == NULL || x[n - 1u] == 0.0));
    free(x);
    CHECK(oad_sound_save("no-such-folder/a.wav", 0) == OAD_SOUND_ERR_FILE);
    CHECK(oad_sound_listen("", 0) == 0); /* again, in place of the first */
    oad_sound_deafen();
    oad_sound_silence();
    oad_sound_silence();
    CHECK(oad_sound_playing() == OAD_SOUND_ERR_DEVICE);
    remove(WAV);
    return ohacp_test_report("openanc-designer sound card");
}
