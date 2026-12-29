# 3. Control

> OHACP protocol 1.0 · **Draft (not frozen)** · [中文](../zh/03-control.md)

Control messages travel on channel 0. The client sends **requests**, the device answers with **responses** and sends **events** on its own.

## 3.1 Message format

**Request** (client → device):

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `opcode` | u8 | 0x01–0x7F (7.3) |
| 1 | `session` | u8 | 0 = not authenticated; otherwise the session obtained by authentication |
| 2 | `seq` | u16 | Request sequence number, see below |
| 4 | body | … | Fixed part, then the TLV part |
| end | `tag` | bytes[4] | Only when `session ≠ 0`: request authentication tag (6.5) |

**Response** (device → client):

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `opcode` | u8 | Same as the request |
| 1 | `session` | u8 | Same as the request |
| 2 | `seq` | u16 | Same as the request |
| 4 | `status` | u8 | Status code (7.6) |
| 5 | body | … | Present only when `status` is `OK` or `ACCEPTED`, unless stated otherwise |

**Event** (device → client):

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `code` | u8 | 0x80–0xFE (7.4) |
| 1 | `session` | u8 | Target session; 0 = all clients |
| 2 | body | … | |

- In the device → client direction a first byte < 0x80 is a response and ≥ 0x80 is an event.
- Notifications on `TX` reach every subscribed app on the phone. A client MUST ignore responses and events whose `session` is not its own (except events with `session = 0`); unauthenticated clients match their responses by `seq` (below).

**Request sequence number `seq`**:

- Unauthenticated requests (`session = 0`): the client picks a random starting value and increments it. When several apps share a link the random start makes collisions unlikely; a collision is resolved by timeout and retry.
- Authenticated requests: each session starts at 1 and strictly increases, never repeating or going back; it is also the replay counter of request authentication (6.5).

## 3.2 TLV

Optional and extensible parts of a message body use TLV:

| Byte | Field | Description |
|---|---|---|
| 0 | `type` | bit 7 `C` (critical); bits 6–0 type number (7.5); 0x7F reserved for extension |
| 1 | `len` | Value length 0–255 |
| 2 | `value` | `len` bytes |

- Unknown type with `C=0`: the receiver MUST skip it.
- Unknown type with `C=1`: the device MUST reject the whole request with `UNSUPPORTED`, the response body being the TLV's type byte; a client MUST discard the whole message.
- For fixed-length values, a `len` larger than defined MUST be accepted and the extra bytes ignored (so fields can be appended later); a smaller `len` is a format error.
- A type may repeat only where this specification says "repeatable"; otherwise the first occurrence applies.
- Nothing may follow the TLV part except `tag`.

## 3.3 Opcode overview

| Opcode | Name | Session required | Defined in |
|---|---|---|---|
| 0x01 | `HELLO` | No | 3.4 |
| 0x02 | `GET_CAPABILITIES` | No | 3.5 |
| 0x03 | `GET_STATUS` | Yes | 3.6 |
| 0x10–0x15 | Binding, authentication, recording access | See 6 | 6.3–6.9 |
| 0x20–0x24 | Recording control | Yes | 5.1–5.3, 5.9 |
| 0x30–0x35 | Acknowledgement and catch-up | Yes | 5.4–5.6 |
| 0x40–0x41 | Control ownership | Yes | 5.7 |
| 0x50–0x52 | Call recording notice | Yes | 5.11 |
| 0x60–0x61 | Noise control | Yes | 3.10 |
| 0x62–0x63 | ANC debugging (development firmware only) | Yes | 3.13 |
| 0x7F | `VENDOR` | Yes | 3.8 |

## 3.4 HELLO (0x01)

The first request a client sends after connecting; negotiates the version. Allowed without authentication.

Request body (fixed part):

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `min_major` | u8 | Lowest major version the client supports |
| 1 | `max_major` | u8 | Highest major version the client supports |
| 2 | `max_minor` | u8 | Minor version supported under `max_major` |
| 3 | `client_rx_max` | u16 | Largest message the client accepts; MUST be ≥ 1024 |

Optional TLV: `CLIENT_NAME` (str, ≤ 32 bytes, for debugging and display only).

Response body:

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `major` | u8 | Selected major version |
| 1 | `minor` | u8 | Selected minor version: the lower of both sides' minor versions under that major version |
| 2 | `dev_rx_max` | u16 | Same as `Info.rx_max_msg` |
| 4 | `dev_tx_max` | u16 | Largest message the device sends, at most 1024 (notifications reach every client, so a larger value announced by one client cannot be relied on) |
| 6 | `max_outstanding` | u8 | Outstanding requests allowed per client, ≥ 1 |
| 7 | `max_sessions` | u8 | Maximum number of concurrent sessions, ≥ 1 |
| 8 | `features` | u32 | Capability bits (7.7) |

If the device's major versions do not intersect `[min_major, max_major]`, it responds with `UNSUPPORTED_VERSION` and a body of its own `[min_major u8, max_major u8]`.

## 3.5 GET_CAPABILITIES (0x02)

Request body: `page u8` (starting at 0).

Response body: `page u8`, `more u8` (1 = another page follows), then TLVs. The device pages as needed so each page fits `dev_tx_max`.

| TLV | Value | Description |
|---|---|---|
| `BRAND` | str | Brand name as written on the product, the same in every interface language; optional, a client treats it as unknown when absent |
| `MODEL` | str | Product model, without the brand name |
| `FW_VERSION` | str | Device firmware version |
| `SDK_VERSION` | u8 major, u8 minor, u16 patch | OHACP firmware SDK version (if used) |
| `VENDOR_ID` | u16 | Bluetooth SIG company identifier of the brand or solution vendor; 0xFFFF if unknown. It may be that of the solution vendor and is no substitute for `BRAND` |
| `CHIP` | str | Chip part number (e.g. "AC7006"), for troubleshooting |
| `CODEC_CAP` | 7 bytes, repeatable | See below |
| `BUFFER_CAP` | u32 `ram_bytes`, u32 `spool_bytes`, u32 `archive_bytes` | Buffer and storage capacity available for recording; 0 if none |
| `BIND_SLOTS` | u8 | Number of bindings that can be stored, ≥ 1 |
| `TIER` | u8 | 0 Nano, 1 Lite, 2 Standard, 3 Pro (display only; MUST NOT be used to infer capabilities) |
| `NOISE_CAP` | u8 `modes`, u8 `anc_levels`, u8 `transparency_levels` | With `NOISE_CONTROL`: supported functions (bits in 3.10), number of ANC levels and of transparency levels (0 means a single level) |
| `SETTING_CAP` | u8 `id`, then the offer; repeatable | With `SETTINGS`: one setting the device offers (3.11) |
| `ACTION_CAP` | u8 `actions`, u8 `find` | Actions the device can carry out (3.12) |
| `LINK_BUDGET` | u16 `call_kbps`, u16 `idle_kbps` | Sustainable ATT payload throughput (kbit/s) measured on this firmware: during a call / idle. The 5th percentile of 1 s window throughput, minimum over all reference phones (method: test T1 in the repository's `docs/m0/`); 0 if not measured. Firmware whose Bluetooth configuration (MTU, PHY, connection parameters, TWS) differs from the measured one MUST be measured again; estimates MUST NOT be used |

`CODEC_CAP` value:

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `codec` | u8 | Codec (7.9) |
| 1 | `rates` | u8 | Supported sample rate bitmap; bit n = sample rate code n (7.10) |
| 2 | `layouts` | u8 | Supported track layout bitmap; bit n = layout code n (7.11) |
| 3 | `durations` | u8 | Supported frame duration bitmap: bit 0 = 7.5 ms, 1 = 10 ms, 2 = 20 ms, 3 = 40 ms, 4 = 60 ms |
| 4 | `min_kbps` | u8 | Lowest bitrate per track (0 for constant-rate codecs) |
| 5 | `max_kbps` | u8 | Highest bitrate per track (0 for constant-rate codecs) |
| 6 | `flags` | u8 | bit 0 `PASSTHROUGH`: forwards encoded frames that already exist on the chip; other bits reserved |

## 3.6 GET_STATUS (0x03)

Empty request body. The response body is TLVs:

| TLV | Value |
|---|---|
| `CALL_STATE` | Same as the `CALL_STATE` event body (5.10) |
| `RECORDING_STATE` | Same as the `RECORDING_STATE` event body; absent when there is no recording |
| `BUFFER_STATE` | Same as the `BUFFER_STATE` event body |
| `STORAGE_FREE` | u32 bytes (devices with storage) |
| `BATTERY` | u8 percent, 0xFF unknown |
| `DEVICE_STATE` | 6 bytes, see 3.12 (devices with that feature) |
| `CAPTURE_POLICY` | 2 bytes, see 5.9 (devices with `AUTO_CAPTURE`) |
| `CONTROLLER` | u8 current controller session, 0 = none |
| `STORAGE_LOST` | u32 cumulative count of unsynced recordings deleted to make room (5.4; devices with `OFFLINE`); a TWS device reports the sum of both earbuds |

## 3.7 Timeouts and retries

- The default response timeout is 3 s; for operations answered with `ACCEPTED` and completed later (such as binding), the corresponding event is authoritative.
- After a timeout the client MAY resend: unauthenticated requests use a new `seq`; authenticated requests MUST use a new `seq`. Device-side handling therefore has to be idempotent, or this specification states how duplicates are handled.
- Every request in this specification is designed so that repeating it has no side effect: a repeated `START_RECORDING` returns the ongoing recording, a repeated `ACK_COMMIT` changes nothing, and a repeated `DELETE_RECORDING` returns `NOT_FOUND`.

## 3.8 Vendor extensions (0x7F)

Request body: `company_id u16` (Bluetooth SIG company identifier) followed by vendor-defined data. A device that does not know the company identifier responds with `UNKNOWN_OPCODE`. Vendor events use event code 0xFE, with a body that also starts with `company_id`. Vendor extensions MUST NOT be used to replace functions defined by this specification.

## 3.9 Robustness

- A device MUST accept any byte sequence at any time without crashing or blocking the call.
- A device SHOULD rate-limit unauthenticated requests (for example at most 10 per second), answering the excess with `BUSY`.
- Unknown opcodes are answered with `UNKNOWN_OPCODE`; clients MUST ignore unknown event codes.

## 3.10 Noise control (0x60–0x61)

Requires feature bit `NOISE_CONTROL`; the device also provides `NOISE_CAP` in its capabilities. `modes` bits: bit 0 `ANC` (active noise cancellation), bit 1 `TRANSPARENCY`, bit 2 `UPLINK_NR` (call uplink noise reduction); other bits reserved. Recordings are not denoised on the earphone: the client processes the recording files on the phone, leaving the recording itself unchanged.

**Noise state** (4 bytes; the `GET_NOISE_CONTROL` response, the first 3 bytes of the `SET_NOISE_CONTROL` request and its response, the `NOISE_STATE` event):

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `listen` | u8 | Listening mode: 0 off, 1 ANC, 2 transparency |
| 1 | `level` | u8 | Level of the current mode, from 1; 0 means the device default |
| 2 | `uplink_nr` | u8 | Call uplink noise reduction: 0 off, 1 on |
| 3 | `flags` | u8 | bit 0 `UPLINK_NR_STOPPED`, bit 1 `ANC_STOPPED`: the device's protection rules stopped that function (below); other bits reserved |

### GET_NOISE_CONTROL (0x60)

Any session. Empty request body. Response body: the noise state.

### SET_NOISE_CONTROL (0x61)

Any session; no permission bit is needed. Request body: `listen u8`, `level u8`, `uplink_nr u8`. A mode not declared in `NOISE_CAP`, or a `level` above the number of levels, is answered with `UNSUPPORTED`; other invalid values with `INVALID_PARAM`. On success the response body is the noise state now in effect. The device stores the setting persistently (cleared by a factory reset). Setting a function on again clears its `*_STOPPED` flag and tries again.

When the setting changes (including by the user on the earphone, for example a button), the device sends `NOISE_STATE` (0x8A) to every session; its body is the noise state.

### Rules

- ANC and transparency only change what the wearer hears; they MUST NOT change the call uplink.
- Processing that acts on a call (uplink noise reduction, and ANC or transparency during a call) MUST NOT make the call worse: it MUST NOT amplify (gain ≤ 1) or remove the voice completely; it SHOULD leave clean input untouched; on clipping, a missed processing deadline, instability or a microphone fault it MUST fade to bypass or off, set the matching `*_STOPPED` flag and send `NOISE_STATE`.
- Changing the setting MUST NOT interrupt a call, a recording or the link, and SHOULD be ramped (no clicks).
- The uplink the device captures for recording (4.1) is what the far end hears, i.e. after uplink noise reduction.

## 3.11 Device settings (0x70–0x71)

Requires feature bit `SETTINGS`. The device lists what it offers with one `SETTING_CAP` per setting in its capabilities; a client shows exactly these settings and does not need to know the model. Recording, the recording notice and noise control keep their own requests (5.9, 5.11, 3.10).

A setting is written as an **entry**: `id u8`, `len u8`, `value`. Ids are assigned in 7.16; a client skips entries with an id it does not know. `SETTING_CAP` holds `id u8` and then the offer:

| Setting | Offer | Value |
|---|---|---|
| `EQ_PRESET` | 2–16 different presets (7.17), u8 each | u8, one of them. `CUSTOM` uses the gains of `EQ_CUSTOM` |
| `EQ_CUSTOM` | `max_db u8` (1–24), then 1–10 centre frequencies in Hz, u16 each, rising, 20–20000 | One i8 per band in steps of 0.5 dB, within ± `max_db` |
| `KEYS` | `gestures u8` (bitmap, 7.18), `functions u32` (bit n = key function n, 7.19; at least two) | For every offered gesture in rising order: function on the left u8, function on the right u8. A device with one set of controls repeats the value |
| `WEAR_DETECTION` | — | u8, 1 = playback pauses when an earbud is taken off |
| `LOW_LATENCY` | — | u8, 1 = low latency for games and video |
| `MULTIPOINT` | — | u8, 1 = connected to two phones or computers at the same time |
| `AUTO_OFF` | 2–16 different times in minutes, u8 each, 0 = never | u8, one of them |
| `PROMPT_VOLUME` | Number of steps u8 (1–100) | u8, 0 (silent) to the number of steps |
| `PROMPT_LANGUAGE` | At least two BCP 47 tags separated by commas | u8, position in the list, from 0 |
| `NAME` | Greatest length in bytes u8 (8–32) | UTF-8 without control characters, 1 byte or more |

Keys apply while no call is ringing or active; what they do in a call is up to the device.

### GET_SETTINGS (0x70)

Any session. Request body: the ids wanted, u8 each; empty = all. Response body: one entry per offered setting asked for. A setting that cannot be read now is left out.

### SET_SETTING (0x71)

Requires permission `CONFIGURE`. Request body: one entry. Response body: the entry now in effect. A setting that is not offered is answered with `UNSUPPORTED`, a value that is not offered with `INVALID_PARAM`. The device stores the value persistently (cleared by a factory reset).

- A change MUST NOT interrupt a call or a recording. During a call (`CALL_STATE` not idle) the device refuses `MULTIPOINT`, `LOW_LATENCY` and `NAME` with `BAD_STATE`, because they may touch the link to the phone.
- After every change, also one made on the device itself, the device sends `SETTING_CHANGED` (0x8D, `session = 0`) with the entry.
- Both TWS earbuds keep the same settings; after they were used apart, the later change wins.

## 3.12 Device state and actions (0x72)

**State.** Requires feature bit `DEVICE_STATE`. The device sends `DEVICE_STATE` (0x8E, `session = 0`) when something changes, and gives the same body as TLV `DEVICE_STATE` in `GET_STATUS`. It has two bytes for each part, in the order left earbud, right earbud, charging case; a device that is not a pair uses the first part for itself.

| Offset | Field | Type | Description |
|---|---|---|---|
| 0, 2, 4 | `level` | u8 | Battery in percent, 0xFF = unknown, or there is no such part |
| 1, 3, 5 | `state` | u8 | bit 0 charging, bit 1 worn, bit 2 in the case; others reserved |

Levels are reported in steps of 1 to 10 percent. `BATTERY` (3.6) remains the lower level of the two earbuds.

**Actions.** `ACTION_CAP` in the capabilities: `actions u8` (bit n − 1 = action n, 7.20), `find u8` (parts that `FIND` can make sound: bit 0 left, bit 1 right, bit 2 case).

### DEVICE_ACTION (0x72)

Request body: `action u8`, `arg u8`. Empty response body. An action that is not offered is answered with `UNSUPPORTED`.

- `FIND` (1), permission `CONFIGURE`: the parts in `arg` sound until a request with `arg = 0`, at most one minute. The sound MUST start quietly and get louder. During a call, or when an earbud in `arg` is worn, the device MUST refuse it with `BAD_STATE`; it stops by itself when a call comes in or the earbud is put on.
- `FACTORY_RESET` (2), permission `ADMIN`: refused with `BAD_STATE` during a call. The device answers first, then resets itself (6.3, 6.9); it may restart. `arg` is 0. Clients MUST ask the user before and say that recordings that are not synchronised yet are lost.

## 3.13 ANC debugging (0x62–0x63)

For the engineers who tune noise cancellation: takes measurements with the microphones of a sample, and loads newly designed filters for a listening test. Requires feature bit `ANC_DEBUG`. Only development firmware (`Info.flags.DEV_MODE = 1`) may declare it; production firmware MUST NOT contain these two requests and answers them with `UNKNOWN_OPCODE`.

- A device with `ANC_DEBUG` supports `ANC_LOAD`; one that also has `OFFLINE` supports `ANC_MEASURE`, others answer it with `UNSUPPORTED`.
- A device that supports `ANC_MEASURE` gives one `CODEC_CAP` in its capabilities with codec `PCM`, only `ANC_MEASURE` (bit 5) in `layouts`, and a single sample rate in `rates`: that of the low-latency path from the microphones to the speaker.
- During a call (`CALL_STATE` is not idle) and while a measurement is running, both requests are answered with `BAD_STATE`. When a call comes in during a measurement, the device MUST stop the measurement at once; the call and its automatic recording are not affected.

### ANC_MEASURE (0x62)

Requires permissions `RECORD` and `STORAGE`. The device records the outer reference microphone and the inner error microphone synchronously, and can play a sweep through its speaker meanwhile. Request body:

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `stimulus` | u8 | 0 `SILENT`: the device makes no sound, an external loudspeaker plays the stimulus; 1 `SWEEP`: the device plays a sweep |
| 1 | `flags` | u8 | bit 0 `KEEP_LISTENING`: keep the current listening mode during the measurement, to compare noise cancellation on and off; only with `SILENT`; others reserved |
| 2 | `repeats` | u8 | Number of sweeps, 1–16; 1 with `SILENT` |
| 3 | Reserved | u8 | 0 |
| 4 | `duration_ms` | u16 | Length of one sweep (or of the whole recording), 100–60000 |
| 6 | `pause_ms` | u16 | Silence after each sweep, 0–5000; 0 with `SILENT` |
| 8 | `start_hz` | u16 | Start frequency, at least 1, below half the sample rate; 0 with `SILENT` |
| 10 | `amplitude` | u16 | Peak of the sweep, full scale is 32767; 0 with `SILENT` |
| 12 | `growth` | u32 | Growth of the frequency, see below; 0 = constant frequency; 0 with `SILENT` |

Response body: `recording_id u32`. Values outside these limits, or an `amplitude` above the limit set in the firmware, are answered with `INVALID_PARAM`; `STORAGE_FULL` when the storage cannot take the whole measurement; `BAD_STATE` when a recording is in progress; `CONTROLLED_BY_OTHER` when another session holds control.

- A measurement is an `ARCHIVE` recording with layout `ANC_MEASURE` (4.2), codec `PCM` and frames of 10 ms. It has no controller and no live audio: a requester that holds control loses it when the measurement starts, and `ACQUIRE_CONTROL` is answered with `CONTROLLED_BY_OTHER` meanwhile. Clients fetch and delete it as in 5.6.
- Its access set (6.9) holds only the binding that requested it. The `RECORDING_STATE` events of a measurement are sent only to the session of that binding, and `GET_STATUS` reports it only there: other clients could not tell from these messages that it is not the recording of a call.
- The device stops by itself after `repeats` × (`duration_ms` + `pause_ms`), rounded up to a whole frame, with reason `DEVICE_LOCAL` in `RECORDING_STATE`; the reason is `CALL_START` when a call stopped it and `ERROR` when it failed. Any session with permission `RECORD` may stop it earlier with `STOP_RECORDING`.
- Without `KEEP_LISTENING`, noise cancellation and transparency MUST be off during the measurement and are restored afterwards. The device SHOULD NOT play any other sound meanwhile.
- Lost frames are reported as gaps as usual. A measurement with gaps is not fit for a design; clients SHOULD repeat it.

**The sweep.** Device and client compute it with the integer formula below, so every sample is identical (vectors in [vectors/04-anc-debug.md](../vectors/04-anc-debug.md)); the client uses it as the reference signal to compute the acoustic path. `rate` is the sample rate; all divisions round down.

- A sweep has `N = rate × duration_ms / 1000` samples, followed by `rate × pause_ms / 1000` zeros.
- `phase` starts at 0 and `step` at `(start_hz × 2^32 / rate) × 2^16`. For n = 0 … N − 1 in turn:
  1. `i = phase >> 23`, `f = (phase >> 7) & 0xFFFF`;
  2. `v = T[i] + (((T[(i + 1) mod 512] − T[i]) × f) >> 16)`, with `T[i] = round(32767 × sin(2π × i / 512))`;
  3. `a = amplitude × min(n, N − 1 − n, F) / F`, with `F = rate / 100` (10 ms fades at both ends);
  4. output sample `x[n] = (v × a) >> 15`;
  5. `phase = (phase + (step >> 16)) mod 2^32`;
  6. `step = min(step + (((step >> 16) × growth) >> 16), 2^47)`.
- `>>` is an arithmetic shift (rounds down). Every sweep starts anew, so all of them are identical.
- To sweep from f1 to f2: `start_hz = f1` and `growth = 2^32 × ln(f2 / f1) / N`. The client computes the factor and sends it, so neither side depends on the other's logarithm.
- **Alignment.** Sample k of the recording is what the microphones gave in the sample period in which the device put out sample k of the stimulus. The computed path therefore includes the device's own processing delay, just as the noise cancellation filters meet it.

### ANC_LOAD (0x63)

Requires permission `CONFIGURE`. Loads a set of filter parameters into RAM in place of the parameters of one listening level, and switches to that level. The parameter block is sent in pieces. Request body:

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `offset` | u16 | Position of this piece in the parameter block |
| 2 | `total` | u16 | Length of the whole parameter block, 32–392 |
| 4 | Data | bytes | This piece, at least 1 byte |

`offset = 0` starts a new transfer; the following pieces MUST join without gaps and keep `total`, otherwise the answer is `INVALID_PARAM` and the client starts again from `offset = 0`. While incomplete, the answer is `OK` with an empty body. After the last piece the device checks the whole block and, if it is good, loads it; the response body is then the noise state now in effect (3.10).

**Parameter block:**

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `design` | u32 | Design number, chosen by the client, not interpreted by the device |
| 4 | `listen` | u8 | 1 ANC, 2 transparency |
| 5 | `level` | u8 | The level it replaces, from 1 up to the number of levels in `NOISE_CAP` (only 1 when that is 0) |
| 6 | `out_limit` | i16 | Output limit of the anti-noise, above 0 |
| 8 | `ff_gain` | i16 | Feedforward gain, Q15, not negative |
| 10 | `fb_gain` | i16 | Feedback gain, Q15, not negative |
| 12 | `nff`, `nfb`, `nmus` | u8 × 3 | Sections of the feedforward, feedback and music compensation filters, 0–6 each |
| 15 | Reserved | u8 | 0 |
| 16 | Filters | 20 × sections | The sections of the feedforward, feedback and music compensation filters in this order; each is `b0 b1 b2 a1 a2`, i32, Q2.29, `y = b0·x + b1·x₁ + b2·x₂ − a1·y₁ − a2·y₂` |
| End | `mac` | bytes[16] | AES-CMAC(K_design, everything before it) |

- K_design is a 128-bit key, one per project, compiled into the development firmware of that project. A wrong `mac` is answered with `NOT_PERMITTED`.
- Besides the signature the device MUST check the parameters themselves: the poles of every section are stable (`|a2| < 1` and `|a1| < 1 + a2`), section counts and gains are in range, and `out_limit` is not above the limit set in the firmware. Otherwise the answer is `INVALID_PARAM`. A block that fails a check leaves the parameters in use unchanged.
- The parameters stay in RAM: they MUST NOT be written to flash and are gone after a restart. The device keeps one set; when another is loaded, the level that the previous one replaced gets its built-in parameters back. The switch that comes with loading does not change the stored noise setting (3.10).
- The switch is ramped. Afterwards `SET_NOISE_CONTROL` can select another mode or level and come back. The protection rules of 3.10 stay in force.
- Only the earbud the client is connected to is affected; the other one is not kept in step.
