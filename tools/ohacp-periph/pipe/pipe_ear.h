/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/* The synthetic earphone of the Designer tests around the emulator's low-latency path. */
#ifndef PIPE_EAR_H
#define PIPE_EAR_H

#include <stdint.h>

/* periph_cfg_t.ear */
void pipe_ear(void *user, int16_t speaker, int16_t *ref, int16_t *err);
/* "noise <level>": loudspeaker noise around the earphone (0: off); "fit <k>": fitting 1 to 5;
 * "speaker <percent>": the speaker reaches the inner microphone louder, as in an earphone that a hand covers;
 * "outer <percent>": the outer microphone hears less (0: blocked).
 * "later <ms> <command>": one of these after so long. 1 if it was one. */
int pipe_ear_command(const char *line);

#endif /* PIPE_EAR_H */
