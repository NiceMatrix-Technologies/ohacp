# 5. Recording and Sync

> OHACP protocol 1.0 · **Draft (not frozen)** · [中文](../zh/05-recording.md)

## 5.1 START_RECORDING (0x20)

Requires permission `RECORD`. Request body:

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `retention` | u8 | 0 `LIVE`, 1 `SPOOL`, 2 `ARCHIVE` (5.4) |
| 1 | `flags` | u8 | bit 0 `STOP_AT_CALL_END`: end the recording automatically when the call ends; other bits reserved |
| 2 | `pref_count` | u8 | 1–8 |
| 3 | preferences | 6 × `pref_count` | `STREAM_CONFIG` entries in priority order, see below |

`STREAM_CONFIG`:

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `layout` | u8 | Track layout (4.2) |
| 1 | `codec` | u8 | Codec |
| 2 | `rate` | u8 | Sample rate code |
| 3 | `duration` | u8 | Frame duration code: 0 = 7.5 ms, 1 = 10, 2 = 20, 3 = 40, 4 = 60 ms |
| 4 | `kbps` | u8 | Bitrate per track; 0 = codec default or constant rate |
| 5 | reserved | u8 | 0 |

Response body: `recording_id u32`, `chosen u8` (index of the selected preference).

- The device picks the first configuration feasible in its current state; if none is feasible it rejects with `NO_SUPPORTED_CONFIG`.
- With a call layout (`UPLINK DOWNLINK DUAL MIX`) and no call in progress, the recording enters the `ARMED` state; the first segment starts when call audio is on the earphone.
- `SPOOL` requires the `SPOOL` capability and `ARCHIVE` requires `OFFLINE`; otherwise the request is rejected with `UNSUPPORTED`.
- When a recording is already in progress: a repeated request from the same controller returns that recording (idempotent); on devices without parallel recordings every other case is rejected with `BAD_STATE`.
- On success the session becomes the controller (5.7) and the device starts sending it live audio.
- `recording_id` is assigned by the device and MUST be unique within one `device_id`: devices with persistent storage use a persisted counter; devices without use a random number. When a factory reset keeps `device_id`, the counter MUST go on and not start again (clients take a known identifier for a recording they already have, so a repeated one loses a recording). The counter SHOULD start at a random value, so that identifiers do not repeat either when the storage is wiped while `device_id` stays. 0 is not a valid `recording_id`. Both TWS earbuds share `device_id` and MUST partition the number space to avoid collisions (for example with the top bit distinguishing left and right).

## 5.2 STOP_RECORDING (0x21)

Request body: `recording_id u32`. The device ends the current segment (`SEGMENT_ENDED`, reason `RECORDING_STOP`), sends `RECORDING_STATE` (`STOPPED`) and responds `OK`. Stopping an already stopped recording also returns `OK`.

## 5.3 SET_STREAM_CONFIG (0x22)

Request body: `recording_id u32`, `pref_count u8`, preferences (as in 5.1). The device ends the current segment and starts a new one with reason `CLIENT_REQUEST` using the new configuration. Response body: `chosen u8`. Clients use it to upgrade once the link is stable.

## 5.4 Retention modes

| `retention` | When the device releases audio data | While disconnected | Capability |
|---|---|---|---|
| `LIVE` | Once handed to the BLE stack | Frames are reported as a gap (`LINK`) | None (all devices) |
| `SPOOL` | After the matching `ACK_COMMIT` from the client | Keeps recording into buffer / flash; caught up after reconnection | `SPOOL` |
| `ARCHIVE` | After `DELETE_RECORDING` | Fully stored, independent of any client | `OFFLINE` |

- In `LIVE` mode the device keeps nothing for acknowledgement and needs only a send buffer of a few KiB, which suits RAM-only low-end devices.
- The `SPOOL` retention buffer MAY be RAM only. Such a device MUST declare feature bit `SPOOL_VOLATILE` (7.7) and put the RAM retention buffer size in `BUFFER_CAP.spool_bytes`; the data is lost when the device powers off or restarts.
- In `SPOOL` / `ARCHIVE` modes the device MUST NOT silently overwrite unacknowledged data. When non-volatile storage runs out it stops writing and reports `GAP` (`STORAGE_FULL`) and `STORAGE_STATE`; when a RAM retention buffer is full it reports `GAP` (`OVERFLOW`) for new frames.
- Exception (making room in `ARCHIVE`): recordings that never reach a client must not block later calls. The device MAY delete the **oldest stopped** `ARCHIVE` recordings to make room for new ones: whole recordings only, oldest first, never the one being recorded, never one a client is fetching; when deleting to keep space in reserve (rather than because the current recording no longer fits) only while no session is authenticated, and never the most recent stopped recording. For each deletion the device increments a cumulative counter (cleared by factory reset, kept across power loss) reported as `STORAGE_LOST` in `GET_STATUS`, so the client can tell the user how many recordings were overwritten before they could be synced.
- Exception: a device declaring `SPOOL_VOLATILE` MAY, when it needs room for new frames, first release frames that were **already delivered** to the client (sent live or by catch-up) but not yet acknowledged; a later catch-up reports them as `GAP` (`NOT_RETAINED`). Frames never delivered MUST NOT be overwritten. Reason: a RAM retention buffer usually holds only seconds; if delivered frames also had to wait for an acknowledgement, the buffer would fill with delivered audio between two acknowledgements and new audio could not get in, while the client usually already has the delivered frames.
- When the device has the `SPOOL` capability, the client SHOULD use `SPOOL` rather than `LIVE`, even if the retention buffer holds only a few seconds: gaps from short congestion can then be caught up.
- Flash writes during a call MUST satisfy principle 5 of 1.5. Implementation guidance: erase enough storage blocks before recording starts or while idle, so that only page programming happens during the call; write from a task with lower priority than call audio, with a bounded length per write.
- In `SPOOL` mode, when live sending falls behind, the device MAY skip the oldest frames to send the newest (the skipped frames stay stored and the client catches up later); such a jump is not reported with `GAP`.

## 5.5 ACK_COMMIT (0x30)

A client MUST acknowledge only **after the audio has been persisted** (the file is `fsync`ed or the database transaction has committed). The sender must be the controller, or hold `STORAGE` and have access to the recording (6.9).

Request body:

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `recording_id` | u32 | |
| 4 | `count` | u8 | Number of tracks |
| 5 | per track | 5 × `count` | `track u8`, `next_seq u32`: every frame of the track with a sequence number below `next_seq` is persisted |

Optional TLV `ACK_RANGE` (repeatable): `track u8`, `from u32`, `to u32` (exclusive), a persisted range after `next_seq` (data received beyond a hole that is still being filled).

- Frames already reported as gaps count as handled; the client acknowledges past them. Exception: gaps with reason `TWS_SWITCH` may still be on the other earbud; the client MUST NOT acknowledge them (`next_seq` stops before the gap, later frames are acknowledged with `ACK_RANGE`).
- The device releases only storage blocks (such as flash erase blocks) fully covered by acknowledgements, and may release them later than the acknowledgement.
- A client SHOULD acknowledge at least every 2 s or whenever it receives a high-watermark `BUFFER_STATE` event. In `LIVE` mode the device ignores acknowledgements.

## 5.6 Listing, queries and catch-up

All storage operations apply only to recordings the caller has access to (6.9); recordings without access do not appear in listings and are answered with `NOT_FOUND` when requested directly. Audio of a TWS device is stored on the earbud that captured it, and a client sees only the part on the earbud it is connected to: a recording with an earbud role switch has the same identifier on both, each lists and describes only the segments it captured (segment numbers need not start at 0), durations and byte counts cover that part only, and `start_utc_s` is the same.

### LIST_RECORDINGS (0x31)

Requires permission `STORAGE`. Request body: `start u16`, `max u8`. Response body: `total u16`, `count u8`, then `count` records of 22 bytes:

| Offset | Field | Type |
|---|---|---|
| 0 | `recording_id` | u32 |
| 4 | `state` | u8 (as in `RECORDING_STATE`) |
| 5 | `retention` | u8 |
| 6 | `layout` | u8 |
| 7 | `track_count` | u8 |
| 8 | `segments` | u16 |
| 10 | `start_utc_s` | u32 (UTC seconds, 0 if unknown, see 5.9) |
| 14 | `duration_ms` | u32 |
| 18 | `stored_bytes` | u32 |

### GET_RECORDING_INFO (0x32)

Request body: `recording_id u32`, `from_segment u16`. Response body: `recording_id u32`, `more u8`, `count u8`, then `count` segment records (as many as fit the message limit; `more = 1` means further segments follow and the client continues from the last segment number + 1), then TLVs:

- Segment record = the `SEGMENT_STARTED` event body from offset 4 (`segment` through the track descriptors), followed by `end_reason u8` and `end_seq u32` per track (0xFFFFFFFF while the segment is still open).
- Optional TLV `RETAINED` (repeatable): `track u8`, `from u32`, `to u32`, a range of frames still stored on the device and not yet acknowledged. The client uses it to decide what to fetch.
- Optional TLV `CALL_NUMBER`: number of the other party (5.12).
- A device MAY keep the descriptions of only its most recent segments. Frames of a segment whose description is no longer kept MUST be treated as not retained (reported as `NOT_RETAINED` by catch-up), because a client that missed the description cannot parse them.

### FETCH (0x33)

Request body: `recording_id u32`, `tracks u8` (track bitmap), `from u32`, `to u32` (exclusive; 0xFFFFFFFF = to the end). Response body: `handle u8`.

The device then sends catch-up messages on channel 2 and a `FETCH_DONE` event when finished or aborted. Catch-up message format:

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `hdr` | u8 | As in 4.6; `kind` may only be `FRAMES`, `GAP` or `SILENCE` |
| 1 | `handle` | u8 | |
| 2 | `seq` | u32 | Full sequence number of the first frame |
| 6 | body | … | As in 4.6 |

- A fetch covers only frames captured when the request arrives ("to the end" means up to the capture position at that time); later frames come through the live channel or a later fetch.
- The frames of one catch-up message belong to one segment (no segment boundary inside a message); the client parses them with the description of the segment their sequence numbers fall in.
- Frames in the range that the device no longer stores are reported as `GAP` with the original gap reason, or `NOT_RETAINED` (released after acknowledgement, or under the exception in 5.4). Frames that belong to no segment captured by this earbud (recordings with an earbud role switch) are reported with reason `TWS_SWITCH`.
- `FETCH_DONE` is sent after the last catch-up message.
- Frame data is encrypted with the key of the session that started the fetch (6.6).
- `FETCH_CANCEL` (0x34): request body `handle u8`; the device stops sending and sends `FETCH_DONE` (`CANCELLED`).
- The device MAY limit the number of concurrent fetches and reject further ones with `BUSY`.

### DELETE_RECORDING (0x35)

Request body: `recording_id u32`. Deletes all data of the recording on the device. A recording in progress is rejected with `BAD_STATE`; a missing one is answered with `NOT_FOUND`.

## 5.7 Control ownership

- At any time at most one session is the **controller**: it can start, stop and change recordings and receives live audio. In 1.0 live audio is sent only to the controller.
- A session whose `START_RECORDING` succeeds becomes the controller automatically.
- `ACQUIRE_CONTROL` (0x40): succeeds when there is no controller, otherwise rejected with `CONTROLLED_BY_OTHER`. On success, if a segment is being captured, the device first re-sends that segment's `SEGMENT_STARTED` to this session, then `POSITION`, then live audio. The re-sent `first_seq` may lie before the position the client has already processed; the client MUST NOT move back and only updates the segment description.
- `RELEASE_CONTROL` (0x41): gives up control; control is also released when the session ends.
- Non-controllers calling 0x20–0x22 or 0x35 are rejected with `CONTROLLED_BY_OTHER`; queries, catch-up and acknowledgements are not restricted by control.
- The device sends `CONTROL_CHANGED` whenever the controller changes.

## 5.8 Disconnection and recovery

1. When the link drops, all sessions end. A `LIVE` recording keeps counting frames but stores no data; a `SPOOL` recording keeps storing into its retention buffer until the buffer is full (later frames are `OVERFLOW` gaps). The device ends either when there has been no controller for 10 minutes or when the call ends (with `STOP_AT_CALL_END`).
2. After reconnecting, the client performs `HELLO` → authentication → `GET_STATUS`.
3. With a recording in progress it calls `ACQUIRE_CONTROL`. The device first re-sends the current segment's `SEGMENT_STARTED` (5.7), then `POSITION`, then for frames from the disconnected period: `GAP` (reason `LINK`) in `LIVE` mode; in `SPOOL` mode they are kept for catch-up.
4. With the `SPOOL` / `OFFLINE` capability the client uses `LIST_RECORDINGS` and `GET_RECORDING_INFO` to find unacknowledged ranges, fetches them with `FETCH`, persists them and sends `ACK_COMMIT`.
5. The client de-duplicates by (`device_id`, `recording_id`, track, frame sequence number).

### Earbud role switch

When a TWS device switches its primary earbud during a recording, the recording goes on and stays one recording:

1. The old primary ends the current segment (reason `TWS_SWITCH`), drops the link and stops capturing. The new primary keeps `recording_id`, retention mode, configuration and access set (6.9) and starts a new segment with reason `TWS_SWITCH` when call audio is on it.
2. Segment numbers and frame sequence numbers continue. `first_seq` of the new segment skips the time not captured between the two segments and MUST be greater than every sequence number the old primary may have used; when the old primary disappeared without telling its exact position, the new one SHOULD leave a margin.
3. Each earbud keeps the audio it captured; audio is not moved between them. The old primary's part is retained as in 5.4 until a client connects to it again.
4. If no call audio reaches the new primary within 30 s, it treats the call as ended (a recording with `STOP_AT_CALL_END` ends). Until then it answers `GET_RECORDING_INFO` and `FETCH` for this recording with `BUSY`.
5. After reconnecting the client continues with the steps above. A recording that a left or right earbud (`Info.component`) answers with `NOT_FOUND` MUST be treated as possibly on the other earbud. Frames missing before a segment that starts with `TWS_SWITCH` are a gap with reason `TWS_SWITCH` in `LIVE` mode; in `SPOOL` / `ARCHIVE` mode they are caught up as usual, and frames the connected earbud does not have come back as `TWS_SWITCH` gaps.
6. The client MUST treat `TWS_SWITCH` gaps as possibly recoverable: it does not acknowledge them and remembers them, and fetches them when an earbud it connects to later describes them in `GET_RECORDING_INFO`. It MAY hand the recording to the user meanwhile, with the gap shown.
7. The device MAY tell the other earbud about the client's `ACK_COMMIT` and `DELETE_RECORDING` for such a recording. The other earbud MAY delete its part on that account only when every frame it captured was acknowledged.

## 5.9 Time sync and automatic recording

### TIME_SYNC (0x24)

Any session may send it. Request body: `utc_ms u64` (client's current UTC time in milliseconds). Response body: `device_us u64` (device time when the request was received). The device uses it to compute `start_utc_s` of recordings: when the first audio was captured, or, before that, when the recording was created. Recordings made since the device started, but before the synchronisation, SHOULD get their time then; 0 means it is still unknown. Clients SHOULD send it once after each authentication.

### SET_CAPTURE_POLICY (0x23)

Requires the `AUTO_CAPTURE` capability and permission `CONFIGURE`. Request body: `policy u8` (0 off, 1 record calls automatically), `retention u8` (`SPOOL` or `ARCHIVE`), `flags u8` (as in 5.1), `pref_count u8`, preferences. The device stores the policy persistently (cleared by factory reset) and from then on starts a recording automatically at the start of every call (no client needs to be connected), sending `RECORDING_STATE` with reason `AUTO_POLICY`. Rules:

- One recording per call: a recording started by the policy ends when the call ends (`STOP_AT_CALL_END` is always treated as set); until then the "no controller for 10 minutes" rule of 5.8 does not apply to it.
- When a recording ends before its call does (for example because a client stopped it), the device MUST NOT start another one by itself in the rest of that call: not when call audio leaves the device and comes back, not when the call was on hold, and not on the other earbud after a role switch. A client MAY still start one. The next call is recorded again.
- If a recording is already in progress when the call starts (for example one started by a client and waiting for the call), that recording records the call; no second one is started.
- With no binding holding `STORAGE` permission nothing is recorded (the access set would be empty, see 6.9).
- With no room in the retention buffer or storage the call is not recorded; `ARCHIVE` makes room as in 5.4.
- A connected client MAY take over the recording with `ACQUIRE_CONTROL` (live); otherwise it is caught up later as in 5.8 step 4.
- On a TWS device only the primary earbud starts recordings by itself; after a role switch the same recording goes on, no second one is started (5.8).
- The device MUST give the policy in force as TLV `CAPTURE_POLICY` in `GET_STATUS`: `policy u8`, `retention u8` (0 when off). When it changes, the device sends the same body to every session as event `CAPTURE_POLICY` (0x8F, `session = 0`), so that the switch in every client shows what the device does, whoever changed it.

## 5.10 State events

| Event | Code | Body |
|---|---|---|
| `CALL_STATE` | 0x80 | `state u8` (0 idle, 1 incoming, 2 outgoing, 3 active, 4 held), `route u8` (0 none, 1 on the earphone, 2 not on the earphone), `sco_codec u8` (0 unknown, 1 CVSD, 2 mSBC, 3 LC3-SWB, 4 LE Audio LC3) |
| `RECORDING_STATE` | 0x81 | `recording_id u32`, `state u8` (0 stopped, 1 waiting for call, 2 capturing, 3 paused), `retention u8`, `reason u8` (7.15) |
| `BUFFER_STATE` | 0x84 | `level u8` (percent), `pending_bytes u32`, `flags u8` (bit 0 high watermark ≥ 75%, bit 1 an overflow occurred) |
| `STORAGE_STATE` | 0x85 | `free_bytes u32`, `flags u8` (bit 0 full) |
| `FETCH_DONE` | 0x86 | `handle u8`, `status u8` (status code; `CANCELLED` when cancelled) |
| `CONTROL_CHANGED` | 0x88 | `controller u8` (session, 0 = none) |

`BUFFER_STATE` is sent when crossing 50%, 75% and 90% and on overflow, at most once per second. `CALL_STATE` and `RECORDING_STATE` are sent to all clients (`session = 0`) on every change (measurements are an exception, 3.13). `STORAGE_STATE` SHOULD be sent when the storage is full, and again once all the space of deleted recordings can be used: erasing may have to wait for the end of a call, long after the deletion was answered.

## 5.11 Call recording notice (0x50–0x52)

Requires feature bit `RECORDING_NOTICE`; the device also gives `NOTICE_CAP` (`flags u8`, `max_ms u16`) in its capability page: `flags` bit 0 `UPLINK` (the notice is mixed into the call uplink, the other party hears it), bit 1 `LOCAL` (the wearer hears it), bit 2 `WRITABLE` (clients can write the notice audio; otherwise only a notice built into the firmware); `max_ms` is the longest notice in milliseconds.

Whether a notice is needed, and what kind, is the user's decision under their local law; this specification only defines how the notice plays. When the device lacks `UPLINK`, the client must tell the user that the other party will not hear the notice.

**Notice state** (responses of `GET_RECORDING_NOTICE` and `SET_RECORDING_NOTICE`):

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `enabled` | u8 | 0 off, 1 on |
| 1 | `flags` | u8 | bit 0 `BUILTIN`: the current notice is built into the firmware; others reserved |
| 2 | `clip_ms` | u16 | Duration of the current notice audio, 0 = none |
| 4 | `clip_crc` | u32 | CRC-32 of the notice audio (IEEE 802.3, same as zlib `crc32`), 0 when none |
| 8 | `lang_len` | u8 | ≤ 35 |
| 9 | `lang` | bytes | Language tags, BCP 47, comma separated (e.g. `zh-Hans,en`), for display only |

### GET_RECORDING_NOTICE (0x50)

Any session. Empty request body. Response body: the notice state.

### SET_RECORDING_NOTICE (0x51)

Requires permission `CONFIGURE`. Request body: `enabled u8`. The device stores it persistently (cleared by a factory reset); the response body is the new notice state. Switching on without notice audio is rejected with `BAD_STATE`.

### WRITE_NOTICE_AUDIO (0x52)

Requires `NOTICE_CAP.flags.WRITABLE` and permission `CONFIGURE`; rejected with `BAD_STATE` during a call (`CALL_STATE` not idle). Request body:

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `offset` | u32 | Position of this chunk in the notice audio |
| 4 | `total` | u32 | Total notice audio length in bytes |
| 8 | `crc` | u32 | CRC-32 of the whole notice audio |
| 12 | `lang_len` | u8 | ≤ 35 |
| 13 | `lang` | bytes | Language tags |
| 13 + `lang_len` | data | bytes | This chunk of audio |

- The notice audio is a sequence of IMA ADPCM frames (4.3), 8 kHz, 20 ms (160 samples, 84 bytes per frame). `total` must be a multiple of 84 and fit within `max_ms`.
- `offset = 0` starts a new write: the device drops the current notice audio at once (`clip_ms = 0`, `enabled` unchanged). Later chunks must follow on (`offset` equals the bytes written so far) with the same `total`, `crc` and `lang`; otherwise the device answers `INVALID_PARAM` and the client starts again from `offset = 0`.
- When `total` bytes are written the device checks the CRC: if it matches, the audio becomes the current notice (`OK`); otherwise `INVALID_PARAM` and the device has no notice audio.

### Playback rules

1. With `enabled = 1`, whenever a recording starts capturing a call (layouts `UPLINK`, `DOWNLINK`, `DUAL`, `MIX`), the device plays the notice once in that call: with `UPLINK` mixed into the call uplink (before the uplink capture point of 4.1), the wearer's voice 6 dB lower while it plays, with ramps at both ends; with `LOCAL` also to the wearer. Pausing and resuming or new segments in the same call do not play it again.
2. **Recording comes before the notice.** The notice MUST NOT delay, pause or end capture: capture starts with the call as usual; the notice is mixed into the uplink and, when played, appears in the recording. Reason: the recording matters most to the user, who may need it even when the notice did not play; whether the other party was told is reported truthfully by the result (rule 6).
3. If the notice cannot start within 1 s after the call audio appears (no notice audio, uplink processing not running), the device gives up the notice, reports the result and keeps capturing.
4. Without `UPLINK` the device plays the notice to the wearer only and captures as usual.
5. Playing must never block or interrupt the call; when the notice is cut short (call ended, processing overrun, read failure) the device reports `INCOMPLETE` and capture is not affected.
6. After each notice (played or not) the device sends `NOTICE_STATE` (0x8B, `session = 0`) to all sessions: `recording_id u32`, `result u8`:

| Value | Result |
|---|---|
| 0 | `PLAYED`: mixed into the call uplink |
| 1 | `LOCAL_ONLY`: played to the wearer only (device without `UPLINK`) |
| 2 | `NO_AUDIO`: no notice audio |
| 3 | `UNAVAILABLE`: could not start within 1 s |
| 4 | `INCOMPLETE`: cut short while playing |

## 5.12 Number of the other party

Requires feature bit `CALL_NUMBER`. The earphone learns the number from the phone through the hands-free profile (`+CLIP` for incoming calls, `+CLCC` for outgoing ones). A phone can withhold it, and calls of messaging apps usually have none; nothing is reported then.

The number of a call recording is reported in two places with the same content:

- the TLV `CALL_NUMBER` in the response of `GET_RECORDING_INFO`;
- the event `CALL_NUMBER` (0x8C): `recording_id u32`, then the content below. The device sends it as soon as it knows the number of the recording, and again to a session that acquires control (5.7) of a running recording.

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `direction` | u8 | 0 unknown, 1 incoming, 2 outgoing |
| 1 | `number` | bytes | 1–24 ASCII characters out of `0-9 + * #`, encrypted (6.6) |

- Responses and events reach every subscribed app on the phone (3.1). The device MUST encrypt the number and MUST send the event only to the controller and to sessions that can access the recording (6.9).
- A recording has the number of its first call. Once reported it does not change, neither with a waiting call nor with later calls in the same recording.
- The device MUST NOT report the phone's own number as the other party. During internet calls some phones give their own number in `+CLCC`; the device SHOULD learn it with `AT+CNUM` first and report nothing when they are the same.
- The device keeps the number with the recording (both earbuds, 5.8) and deletes both together. It MUST NOT write the number to logs.
- A client ignores a number that contains other characters after decryption.
