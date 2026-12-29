# 4. Audio

> OHACP protocol 1.0 · **Draft (not frozen)** · [中文](../zh/04-audio.md)

## 4.1 Sources and capture points

| Source | Code | Capture point (devices SHOULD meet it as closely as possible) |
|---|---|---|
| Uplink | 1 | The user's voice: after echo cancellation / noise reduction, before the call encoder; or the frames produced by the call encoder (passthrough) |
| Downlink | 2 | The remote party's voice: after call decoding and packet-loss concealment, before volume / EQ / sidetone mixing; or the encoded frames received over the air (passthrough) |
| Mix | 3 | Saturating sum of uplink and downlink at the same sample rate |
| Ambient | 4 | The microphone outside calls (requires the `AMBIENT` capability) |
| Reference microphone | 5 | The unprocessed outer microphone, as the noise cancellation filters get it (3.13) |
| Error microphone | 6 | The unprocessed inner microphone, as the noise cancellation filters get it (3.13) |

- Capture MUST be a **read-only tap** on the call path: the capture callback only performs an O(1) copy; when the buffer is full it drops data and records a gap, and never waits.
- A device that cannot obtain separate uplink and downlink MUST NOT declare `DUAL`; it may only declare `MIX` or a single direction.

## 4.2 Track layouts

The tracks of a recording are determined by its **layout** (codes in 7.11):

| Layout | Code | Tracks |
|---|---|---|
| `UPLINK` | 0 | Track 0 = uplink |
| `DOWNLINK` | 1 | Track 0 = downlink |
| `DUAL` | 2 | Track 0 = uplink, track 1 = downlink, same clock, encoded separately |
| `MIX` | 3 | Track 0 = mix |
| `AMBIENT` | 4 | Track 0 = ambient microphone |
| `ANC_MEASURE` | 5 | Track 0 = reference microphone, track 1 = error microphone, same clock; only for the measurements made by `ANC_MEASURE` (3.13) |

Track numbers are 0–3; 1.0 uses only 0 and 1.

Clients MUST ignore recordings whose layout they do not know: this is not an error; they do not fetch, acknowledge or delete them and do not show them to the user. A client that only records calls treats `ANC_MEASURE` as an unknown layout.

## 4.3 Codecs and frame formats

Codec codes are listed in 7.9. **One frame** of each codec is defined below; `spf` is the number of samples per frame, determined by sample rate and frame duration.

| Codec | Frame content | Frame length | Sample rates | Frame durations |
|---|---|---|---|---|
| `PCM` | S16LE mono samples | Fixed 2 × `spf` | Any | 10 / 20 ms |
| `IMA_ADPCM` | 4-byte frame header + `spf/2` bytes (below) | Fixed 4 + `spf/2` | 8 / 16 kHz | 10 / 20 / 40 / 60 ms |
| `MSBC` | The 57-byte mSBC frame defined in HFP Appendix A (starting with sync word 0xAD), **without** the H2 header and padding byte | Fixed 57 | 16 kHz | 7.5 ms (120 samples) |
| `CVSD` | The 64 kbit/s HFP CVSD bit stream: 8 bits per 8 kHz output sample; the earliest bit is bit 0 of the first byte [bit order to be verified in M0] | Fixed `spf` (`spf` counted at 8 kHz) | 8 kHz | 7.5 / 10 / 20 ms |
| `OPUS` | One RFC 6716 Opus packet, mono | Variable, ≤ 255 | 8 / 12 / 16 / 24 / 48 kHz | 10 / 20 / 40 / 60 ms |
| `SPEEX` | One Speex frame (narrowband or wideband mode) | Variable, ≤ 255 | 8 / 16 kHz | 20 ms |
| `LC3` | Reserved: MUST NOT be used until the licensing review is complete | — | — | — |

### IMA ADPCM frame

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `predictor` | s16 | Predicted value before decoding the first sample |
| 2 | `step_index` | u8 | 0–88 |
| 3 | reserved | u8 | 0 |
| 4 | data | bytes[`spf/2`] | Sample k is in byte k/2: low nibble for even k, high nibble for odd k |

- Encoding and decoding use the standard IMA ADPCM step table (89 entries) and index table (see [vectors/03-codecs.md](../vectors/03-codecs.md)).
- Every frame decodes independently: the header carries the full decoder state, so a lost frame does not affect later frames.
- `spf` MUST be even.

### Passthrough

`CODEC_CAP.flags.PASSTHROUGH=1` means the device forwards encoded frames that already exist on the call link (mSBC, CVSD) without re-encoding. Frames lost over the air do not exist; the device MUST report them as a gap with reason `SOURCE_LOSS` (the client may apply its own packet-loss concealment).

## 4.4 Segments

A segment is a part of a recording whose **codec configuration and clock are both continuous**. The device MUST end the current segment, and start a new one when capture resumes, on: codec configuration change, call end or start, audio route leaving or returning to the earphone, call codec change (CVSD ↔ mSBC), TWS switch, device restart.

### SEGMENT_STARTED event (0x82)

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `recording_id` | u32 | |
| 4 | `segment` | u16 | Starts at 0 within the recording, incrementing; numbers may be skipped at an earbud role switch (5.8) |
| 6 | `reason` | u8 | Start reason (7.13) |
| 7 | `layout` | u8 | Track layout |
| 8 | `track_count` | u8 | 1–4 |
| 9 | track descriptors | 22 × `track_count` | See below |

Track descriptor:

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `track` | u8 | Track number |
| 1 | `source` | u8 | Source code (4.1) |
| 2 | `codec` | u8 | Codec |
| 3 | `rate` | u8 | Sample rate code |
| 4 | `spf` | u16 | Samples per frame |
| 6 | `kbps` | u8 | Target bitrate per track; 0 for constant-rate codecs |
| 7 | `frame_bytes` | u16 | Fixed frame length; 0 = variable (each frame is preceded by a 1-byte length) |
| 9 | `flags` | u8 | bit 0 `ENCRYPTED`; bit 1 `PASSTHROUGH`; bit 2 `ANCHOR_VALID`; other bits reserved |
| 10 | `first_seq` | u32 | Frame sequence number of the segment's first frame |
| 14 | `anchor_us` | u64 | Device time (4.8) of the first sample of the first frame; 0 when `ANCHOR_VALID=0` |

### SEGMENT_ENDED event (0x83)

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `recording_id` | u32 | |
| 4 | `segment` | u16 | |
| 6 | `reason` | u8 | End reason (7.14) |
| 7 | `track_count` | u8 | |
| 8 | per track | 5 × `track_count` | `track u8`, `end_seq u32` (last frame sequence number of the segment + 1) |

## 4.5 Frame sequence numbers

- Each (recording, track) has a 32-bit frame sequence number that starts at 0 and is **continuous across segments**: a new segment's `first_seq` equals the previous segment's `end_seq`.
- Every frame takes one sequence number, including frames later reported as gap or silence.
- The media time of frame n of a segment (n = seq − `first_seq`) is `anchor_us` + n × `spf` / sample rate (the time relation between segments is given by their own `anchor_us`).
- Live messages carry only the low 16 bits `seq16`. The receiver restores the full number with a forward-only rule: when the next expected number is `next`, full number = `next` + ((`seq16` − `next`) mod 2^16).
- The device MUST send `POSITION` metadata (4.6) at the start of every segment, whenever a client (re)starts receiving live audio, and whenever two consecutive messages of one track differ in sequence number by ≥ 32768.

## 4.6 Live audio messages (channel 1)

Each message belongs to one track:

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `hdr` | u8 | bits 7–6 `kind`; bits 5–4 `track`; bits 3–0 `n` (meaning depends on `kind`) |
| 1 | `seq16` | u16 | Low 16 bits of the first frame's sequence number |
| 3 | body | … | |

| `kind` | Name | `n` | Body |
|---|---|---|---|
| 0 | `FRAMES` | Frame count − 1 (1–16 frames) | Consecutive frames; when `frame_bytes = 0` each frame is preceded by `len u8` |
| 1 | `GAP` | Gap reason (7.12) | `count u16`: number of missing frames starting at `seq16`; gaps longer than 65535 frames are split into several messages |
| 2 | `SILENCE` | 0 silence detection / DTX, 1 microphone muted | `count u16`: number of real-silence frames starting at `seq16` |
| 3 | `META` | Subtype | See below |

`META` subtypes:

| `n` | Name | Body |
|---|---|---|
| 0 | `POSITION` | `recording_id u32`, `segment u16`, `seq u32` (full sequence number; its low 16 bits MUST equal `seq16`) |
| 1 | `TIME_ANCHOR` | `anchor_us u64`: device time of the first sample of frame `seq16` |
| 2–15 | Reserved | Receivers MUST ignore them |

- Frame data in `FRAMES` is encrypted as in 6.6; length bytes and the message header are not encrypted.
- The device SHOULD put as many frames into one message as fit within 100 ms of packing delay (counted from the first sample of the message's first frame), to reduce the number of link packets (2.9). Because frame completion and send opportunities are not aligned, a message may carry one frame fewer than the value calculated in 2.9.

## 4.7 Gaps and silence

- Frames that should exist but were not captured, stored or sent MUST be reported with `GAP`, with as precise a reason as possible; they MUST NOT be replaced by silence frames.
- When a client sees a sequence jump in the live stream without a matching `GAP`: if the recording's `retention` is `SPOOL` or `ARCHIVE`, the frames are pending catch-up (5.6); if it is `LIVE`, they are recorded as a gap with reason `UNKNOWN`.
- Real silence (silence detection, microphone muted during a call) MAY be sent as `SILENCE` to save bandwidth; the client fills it with silence when decoding.
- Capture stopping (call ended, audio routed away from the earphone) is not a gap but the end of a segment; the time between two segments follows from their `anchor_us`, and the client shows it as "not captured".

## 4.8 Device time and alignment

- Device time is a monotonic 64-bit microsecond counter starting at device boot and not reset by connections; after a device restart a new segment MUST begin.
- Uplink (microphone ADC clock) and downlink (phone call clock) drift apart; on long calls the drift can reach tens to hundreds of milliseconds. A device SHOULD send a `TIME_ANCHOR` for each track about every 10 s, and the client uses them to align the two tracks (for example by resampling or inserting / removing a few samples).
- With `ANCHOR_VALID=0` (device cannot provide time) the client derives time from frame counts and does not promise exact dual-track alignment in its UI.

## 4.9 Downgrade and configuration changes

- When a recording starts, the client provides an ordered configuration preference list (5.1); the device picks the first feasible configuration. The device may only use configurations from that list.
- When the live send backlog stays above a device threshold, the device MAY downgrade to the next feasible configuration in the list: first send `GAP` (reason `CONGESTION`) for the dropped frames, then end the current segment and start a new one with reason `DOWNGRADE`.
- At least 10 s MUST pass between two downgrades, and the device MUST NOT upgrade on its own; upgrades are requested by the client with `SET_STREAM_CONFIG` (5.3).

### Client start and upgrade

"Required throughput" below is computed with the method of 2.9 at the current ATT MTU; `call_kbps` comes from `LINK_BUDGET` (3.5) and counts as 0 when absent.

- **Start:** the first entry of the `START_RECORDING` preference list MUST NOT need more than 50 % of `call_kbps`. When `call_kbps` is 0, or no configuration supported by the device meets this, the first entry MUST be the supported configuration with the lowest required throughput. The following entries SHOULD list configurations with lower required throughput, in the client's quality order, for the device to downgrade to.
- **Upgrade:** the client MAY only upgrade by one step (the next better configuration in its quality order that the device supports), and only when all of the following hold:
  - the current segment has lasted ≥ 30 s without `CONGESTION` / `OVERFLOW` gaps, and `BUFFER_STATE` has not reached 50 %;
  - when `call_kbps` is not 0, the new configuration needs at most 80 % of `call_kbps`;
  - ≥ 60 s have passed since the device's last downgrade (`DOWNGRADE` segment);
  - fewer than 3 upgrades have happened in this call (or recording), and during this call the new configuration has not been downgraded from or rejected by the device.
- When `call_kbps` is 0, upgrades are limited only by the time, congestion and count conditions; device downgrades are the safety net.
- These ratios and times are design targets and may be adjusted after M0 measurements.
