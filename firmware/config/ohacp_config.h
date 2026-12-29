/*
 * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
 * SPDX-License-Identifier: Apache-2.0
 */
/*
 * Firmware configuration template and the default used by host builds. A vendor project copies
 * this file, adjusts the values, and puts its copy first on the include path. All buffers are
 * static and sized from these values; nothing is allocated at run time.
 */
#ifndef OHACP_CONFIG_H
#define OHACP_CONFIG_H

/* Generated selection (tools/ohacp-configure, ADR-0012): -DOHACP_USER_CONFIG='"ohacp_user_config.h"'.
 * Its values take precedence over everything below; ohacp_config_check.h verifies the result. */
#ifdef OHACP_USER_CONFIG
#include OHACP_USER_CONFIG
#endif

/* Profiles: predefined sets of the values below, e.g. -DOHACP_PROFILE_NANO for the smallest
 * earphones (ADR-0011). Values set before this point (by the profile or -D) take precedence. */
#ifdef OHACP_PROFILE_NANO
#include "ohacp_profile_nano.h"
#endif

/*
 * Development firmware: binding needs no physical confirmation (Info flag DEV_MODE).
 * MUST be 0 in production firmware (spec 6.3).
 */
#ifndef OHACP_CFG_DEV_MODE
#define OHACP_CFG_DEV_MODE 0
#endif

/*
 * ANC debugging (spec 3.13, ADR-0014): ANC_MEASURE records the ANC microphones on flash, ANC_LOAD
 * takes signed OpenANC parameters into RAM. Development firmware only (OHACP_CFG_DEV_MODE=1), with
 * OHACP_CFG_ANC_ENGINE and cfg.anc_design_key. Declare OHACP_FEAT_ANC_DEBUG and, for ANC_MEASURE, a
 * CODEC_CAP with PCM, layout ANC_MEASURE and the rate of the low-latency path. Two microphones at
 * 48 kHz are 192 KB per second: that is what the larger defaults here are for.
 */
#ifndef OHACP_CFG_ANC_DEBUG
#define OHACP_CFG_ANC_DEBUG 0
#endif
#if OHACP_CFG_ANC_DEBUG
#ifndef OHACP_CFG_ENC_FRAME_MAX /* 10 ms of PCM at 48 kHz */
#define OHACP_CFG_ENC_FRAME_MAX 960
#endif
#ifndef OHACP_CFG_LIVE_MSG_MAX
#define OHACP_CFG_LIVE_MSG_MAX 1024
#endif
#ifndef OHACP_CFG_ARCHIVE_PROG_PER_POLL
#define OHACP_CFG_ARCHIVE_PROG_PER_POLL 2560
#endif
/* Frames of 10 ms between the low-latency path and ohacp_dev_poll(), 1.9 KB each at 48 kHz: must
 * cover the time between two polls. 2, 4, 8 or 16. */
#ifndef OHACP_CFG_ANC_MEASURE_FRAMES
#define OHACP_CFG_ANC_MEASURE_FRAMES 4
#endif
/* Largest peak of the sweep the earphone plays (32767 = full scale; 8231 = -12 dBFS), and largest
 * output limit that loaded parameters may ask for (16422 = -6 dBFS). Set them for the speaker. */
#ifndef OHACP_CFG_ANC_MEASURE_PEAK_MAX
#define OHACP_CFG_ANC_MEASURE_PEAK_MAX 8231
#endif
#ifndef OHACP_CFG_ANC_LOAD_LIMIT_MAX
#define OHACP_CFG_ANC_LOAD_LIMIT_MAX 16422
#endif
#endif

/* Concurrent authenticated sessions (HELLO max_sessions), >= 1. Each costs ~200 bytes. */
#ifndef OHACP_CFG_MAX_SESSIONS
#define OHACP_CFG_MAX_SESSIONS 2
#endif

/* Stored bindings (BIND_SLOTS), >= 1. Persisted through the platform binding store. */
#ifndef OHACP_CFG_BIND_SLOTS
#define OHACP_CFG_BIND_SLOTS 4
#endif

/* Largest request accepted after reassembly (Info rx_max_msg), >= 64. */
#ifndef OHACP_CFG_RX_MSG_MAX
#define OHACP_CFG_RX_MSG_MAX 128
#endif

/* Unfinished client messages kept at the same time (spec 2.4 requires >= 2). */
#ifndef OHACP_CFG_RX_SLOTS
#define OHACP_CFG_RX_SLOTS 2
#endif

/* Bytes of queued control responses and events (each message costs its length + 2), >= 160 (the
 * events of one segment change) and enough for the GET_CAPABILITIES response. */
#ifndef OHACP_CFG_CTL_TXQ_BYTES
#define OHACP_CFG_CTL_TXQ_BYTES 512
#endif

/* Outstanding requests allowed per client (HELLO max_outstanding), >= 1. */
#ifndef OHACP_CFG_MAX_OUTSTANDING
#define OHACP_CFG_MAX_OUTSTANDING 2
#endif

/* ---- Recording (P3 phase 2) ---- */

/* Audio queue shared by all tracks: encoded frames waiting to be sent (and gap markers). */
#ifndef OHACP_CFG_AUDIO_RING_BYTES
#define OHACP_CFG_AUDIO_RING_BYTES 4096
#endif

/* Largest live audio message built (>= 3 + largest frame + 1). */
#ifndef OHACP_CFG_LIVE_MSG_MAX
#define OHACP_CFG_LIVE_MSG_MAX 768
#endif

/* Largest encoded frame of one track (ADPCM 16 kHz 40 ms = 324, PCM 16 kHz 10 ms = 320). */
#ifndef OHACP_CFG_ENC_FRAME_MAX
#define OHACP_CFG_ENC_FRAME_MAX 324
#endif

/* LIVE: frames older than this are dropped and reported as CONGESTION gaps. */
#ifndef OHACP_CFG_LIVE_MAX_AGE_MS
#define OHACP_CFG_LIVE_MAX_AGE_MS 1000
#endif

/* Queue level (percent) that counts as congestion, and how long before downgrading (spec 4.9). */
#ifndef OHACP_CFG_CONGEST_PCT
#define OHACP_CFG_CONGEST_PCT 50
#endif
/* PCM input (ohacp_dev_capture_pcm: IMA ADPCM / PCM encoded on the earphone). 0 for earphones
 * that only forward their call codec's frames (ohacp_dev_capture_frame): no encoder state and no
 * staging frame per track (about 0.35 KiB of RAM). */
#ifndef OHACP_CFG_PCM_INPUT
#define OHACP_CFG_PCM_INPUT 1
#endif

/* GET_CAPABILITIES answers with ohacp_dev_cfg_t.caps_page, bytes generated at build time by
 * tools/caps-page from the same ohacp_caps_t (saves the TLV writer, ~0.4 KiB). */
#ifndef OHACP_CFG_CAPS_PAGE
#define OHACP_CFG_CAPS_PAGE 0
#endif

/* Stream changes during a recording: SET_STREAM_CONFIG and the automatic downgrade under
 * sustained congestion (spec 5.3). 0: one configuration per recording, chosen at start;
 * SET_STREAM_CONFIG answers UNSUPPORTED and congestion is reported as gaps only. */
#ifndef OHACP_CFG_RATE_ADAPT
#define OHACP_CFG_RATE_ADAPT 1
#endif

#ifndef OHACP_CFG_DOWNGRADE_AFTER_MS
#define OHACP_CFG_DOWNGRADE_AFTER_MS 2000
#endif

/*
 * SPOOL retention in RAM (spec 5.4, feature bits SPOOL + SPOOL_VOLATILE): bytes of the retention
 * store (0 = no SPOOL support; at most 65535). Each frame costs its size + 8 bytes; dual-track
 * IMA ADPCM 16 kHz 20 ms needs about 17 KiB per second. Declare the same value in
 * BUFFER_CAP.spool_bytes.
 */
#ifndef OHACP_CFG_SPOOL_BYTES
#define OHACP_CFG_SPOOL_BYTES 16384
#endif

/* Recordings kept in the retention store at the same time (1-4), and segments described per
 * recording in GET_RECORDING_INFO (older ones are no longer listed). */
#ifndef OHACP_CFG_SPOOL_RECORDINGS
#define OHACP_CFG_SPOOL_RECORDINGS 4
#endif
#ifndef OHACP_CFG_SPOOL_SEGMENTS
#define OHACP_CFG_SPOOL_SEGMENTS 4
#endif

/* Device time of captured audio is available (TIME_ANCHOR, ANCHOR_VALID). */
#ifndef OHACP_CFG_CAPTURE_TIMESTAMPS
#define OHACP_CFG_CAPTURE_TIMESTAMPS 1
#endif

/* ---- Offline recording (ARCHIVE, ADR-0010) ---- */

/*
 * Master switch: 0 removes every ARCHIVE code path at compile time (costs nothing), regardless
 * of OHACP_CFG_ARCHIVE_MAX_SECTORS or the platform's flash callbacks.
 */
#ifndef OHACP_CFG_ARCHIVE
#define OHACP_CFG_ARCHIVE 1
#endif

/* Flash sectors the archive table can track at once (>= geom.sector_count used at mount,
 * including the 2 superblock sectors), <= 250. Each costs 9 bytes of static RAM. 0 disables
 * ARCHIVE even if the platform provides flash callbacks. */
#ifndef OHACP_CFG_ARCHIVE_MAX_SECTORS
#define OHACP_CFG_ARCHIVE_MAX_SECTORS 64
#endif

/* Closed offline recordings listed at once (compact index, about 32 bytes each): how many calls
 * can wait on the earphone for the app. Older ones still on flash beyond this are not listed. */
#ifndef OHACP_CFG_ARCHIVE_RECORDINGS
#define OHACP_CFG_ARCHIVE_RECORDINGS 32
#endif

/* Largest single flash_prog() the migrator (or any caller) may issue. */
#ifndef OHACP_CFG_ARCHIVE_PROG_MAX
#define OHACP_CFG_ARCHIVE_PROG_MAX 64
#endif

/* Bytes ohacp_dev_poll() moves from the RAM retention store to flash for every 10 ms since its
 * last call (at most 200 ms worth at once), so a poll never blocks for long on a slow flash while
 * call audio is active. The default is 25.6 KB per second: enough for two tracks of 16 kHz IMA
 * ADPCM (18 KB per second with record headers). The RAM store must hold what is captured between
 * two polls. */
#ifndef OHACP_CFG_ARCHIVE_PROG_PER_POLL
#define OHACP_CFG_ARCHIVE_PROG_PER_POLL 256
#endif

/* Share of the ARCHIVE area kept erased for the next recording (percent). While no app is
 * connected and no call is on, the oldest stopped recordings are deleted to keep it (spec 5.4):
 * a call cannot erase, so this is how much the next call is sure to get. */
#ifndef OHACP_CFG_ARCHIVE_RESERVE_PCT
#define OHACP_CFG_ARCHIVE_RESERVE_PCT 50
#endif

/* Erase orphaned flash sectors even while call audio is active (ADR-0010 says keep this 0: an
 * erase can take tens of ms and must not share the bus with capture). */
#ifndef OHACP_CFG_ARCHIVE_ERASE_IN_CALL
#define OHACP_CFG_ARCHIVE_ERASE_IN_CALL 0
#endif

/* Automatic call recording (spec 5.9 SET_CAPTURE_POLICY, AUTO_CAPTURE); also needs the
 * platform's setting callbacks and SPOOL or ARCHIVE. 0 removes it at compile time. */
#ifndef OHACP_CFG_AUTO_CAPTURE
#define OHACP_CFG_AUTO_CAPTURE 1
#endif

/* ---- Noise control (spec 3.10, ADR-0013) ---- */

/* GET/SET_NOISE_CONTROL and NOISE_STATE: the app switches the chip's ANC / transparency
 * (port.noise_apply) and uplink noise reduction. Declare NOISE_CAP in the capabilities. */
#ifndef OHACP_CFG_NOISE_CONTROL
#define OHACP_CFG_NOISE_CONTROL 0
#endif

/* Uplink noise reduction (dsp/ohacp_nr, about 4 KiB of RAM): the platform calls
 * ohacp_dev_uplink_process() in its call uplink, after its own processing and before the call
 * codec. Needs OHACP_CFG_NOISE_CONTROL and the dsp/ sources. Off unless the user turns it on;
 * enabling takes effect at the next call, disabling at once (spec 3.10). */
#ifndef OHACP_CFG_NR_UPLINK
#define OHACP_CFG_NR_UPLINK 0
#endif

/* OpenANC engine (dsp/ohacp_anc) for chips without ANC hardware but with a low-latency, per-sample
 * microphone-to-speaker path: the platform calls ohacp_dev_anc_process() for every sample there
 * and gives the parameter tables in ohacp_dev_cfg_t (designed and measured per earphone model).
 * Used only when port.noise_apply is NULL. Needs OHACP_CFG_NOISE_CONTROL and the dsp/ sources. */
#ifndef OHACP_CFG_ANC_ENGINE
#define OHACP_CFG_ANC_ENGINE 0
#endif

/*
 * Call recording notice (spec 5.11, ADR-0015): plays "this call is being recorded" when a call
 * recording starts, mixed into the call uplink through ohacp_dev_uplink_process() (UPLINK) and
 * into what the wearer hears through ohacp_dev_downlink_process() (LOCAL). The audio is written by
 * the app (port.notice_read / notice_write, one clip of at most OHACP_CFG_NOTICE_MAX_MS) or built
 * into the firmware (cfg.notice_builtin). Off by default; the switch is stored on the device.
 */
#ifndef OHACP_CFG_RECORDING_NOTICE
#define OHACP_CFG_RECORDING_NOTICE 0
#endif
#ifndef OHACP_CFG_NOTICE_MAX_MS
#define OHACP_CFG_NOTICE_MAX_MS 8000
#endif
/* Notice audio prefetched from flash for the audio task, in 20 ms frames (84 bytes each): must
 * cover the time between two ohacp_dev_poll() calls (10 frames = 200 ms). */
#ifndef OHACP_CFG_NOTICE_FRAMES
#define OHACP_CFG_NOTICE_FRAMES 10
#endif

/*
 * Number of the other party with each call recording (spec 5.12, ADR-0018): the platform passes the
 * number from its hands-free profile to ohacp_dev_set_call_number(). Kept with the recording and
 * sent encrypted, only to clients that may read it.
 */
#ifndef OHACP_CFG_CALL_NUMBER
#define OHACP_CFG_CALL_NUMBER 0
#endif

/*
 * Device settings, state and actions (spec 3.11, 3.12, ADR-0019, ohacp_dev_settings.h): equalizer, keys,
 * wear detection, name, battery of both earbuds and the case, find the earphone. What is offered is
 * declared in the capabilities; the platform keeps and applies the values.
 */
#ifndef OHACP_CFG_SETTINGS
#define OHACP_CFG_SETTINGS 0
#endif

/*
 * Two earbuds as one device (spec 2.2 and 5.8, ADR-0017, ohacp_dev_tws.h): a recording goes on when
 * the primary role moves to the other earbud, and bindings and settings are kept the same on both.
 * Needs port.tws_send. 0 for single earphones, neckbands and headsets.
 */
#ifndef OHACP_CFG_TWS
#define OHACP_CFG_TWS 0
#endif

#endif /* OHACP_CONFIG_H */
