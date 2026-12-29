/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * IMA ADPCM in the OHACP frame format (spec 4.3): 4-byte header [predictor s16][step_index u8]
 * [reserved u8] followed by spf/2 bytes, sample k in the low nibble of byte k/2 when k is even.
 * Every frame decodes on its own. The encoder (earphone side) needs a few dozen integer
 * operations per sample and 4 bytes of state; the frame decoder is used on the phone, the streaming decoder on the earphone (call recording
 * notice, spec 5.11).
 */
#ifndef OHACP_ADPCM_H
#define OHACP_ADPCM_H

#include <stddef.h>
#include <stdint.h>

#define OHACP_ADPCM_HDR_LEN 4u

typedef struct {
    int16_t predictor;
    uint8_t step_index; /* 0..88 */
} ohacp_adpcm_state_t;

void ohacp_adpcm_init(ohacp_adpcm_state_t *st);
size_t ohacp_adpcm_frame_bytes(uint16_t spf);

/*
 * Encodes spf samples (spf even, > 0) into one frame; st carries over to the next frame.
 * Returns the frame length, or 0 if spf is invalid or cap is too small.
 */
size_t ohacp_adpcm_encode(ohacp_adpcm_state_t *st, const int16_t *pcm, uint16_t spf, uint8_t *frame,
                          size_t cap);

/*
 * Streaming encoder for capture paths that receive PCM in arbitrary blocks: begin a frame
 * (writes the header from the current state), then put samples k = 0 .. spf-1 in order.
 * Produces exactly the bytes of ohacp_adpcm_encode without buffering PCM.
 */
void ohacp_adpcm_frame_begin(const ohacp_adpcm_state_t *st, uint8_t *frame);
void ohacp_adpcm_put_sample(ohacp_adpcm_state_t *st, uint8_t *frame, uint16_t k, int16_t sample);

/*
 * Streaming decoder for the earphone (no PCM buffer): load the frame header into st (returns
 * OHACP_E_MALFORMED for an invalid step index), then get samples k = 0 .. spf-1 in order.
 * Produces exactly the samples of ohacp_adpcm_decode.
 */
int ohacp_adpcm_frame_load(ohacp_adpcm_state_t *st, const uint8_t *frame);
int16_t ohacp_adpcm_get_sample(ohacp_adpcm_state_t *st, const uint8_t *frame, uint16_t k);

/*
 * Decodes one frame into pcm. Returns the number of samples (2 * data bytes), or
 * OHACP_E_MALFORMED for a short frame or an invalid step index, OHACP_E_NOSPACE if pcm is too small.
 */
int ohacp_adpcm_decode(const uint8_t *frame, size_t len, int16_t *pcm, size_t pcm_cap);

#endif /* OHACP_ADPCM_H */
