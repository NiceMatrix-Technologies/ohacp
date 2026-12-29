# 7. Registry

> OHACP protocol 1.0 · **Draft (not frozen)** · [中文](../zh/07-registry.md). Numbers may still change before the protocol is frozen; after freezing they can only be added, never changed or reused.
> P2 turns this registry into a machine-readable format (`spec/registry/`) used to generate constants for every language.

## 7.1 UUIDs

Randomly generated 128-bit base `1dd2xxxx-b28e-4d94-972b-e9266f2e83ca`, with `xxxx` as follows:

| Name | UUID |
|---|---|
| OHACP service | `1dd20001-b28e-4d94-972b-e9266f2e83ca` |
| `Info` | `1dd20002-b28e-4d94-972b-e9266f2e83ca` |
| `RX` | `1dd20003-b28e-4d94-972b-e9266f2e83ca` |
| `TX` | `1dd20004-b28e-4d94-972b-e9266f2e83ca` |
| Reserved | `1dd20005` – `1dd200ff` |

## 7.2 Logical channels

| Value | Name |
|---|---|
| 0 | Control |
| 1 | Live |
| 2 | Bulk |
| 3 | Reserved |

## 7.3 Opcodes

| Value | Name | Session | Permission | Section |
|---|---|---|---|---|
| 0x01 | `HELLO` | No | — | 3.4 |
| 0x02 | `GET_CAPABILITIES` | No | — | 3.5 |
| 0x03 | `GET_STATUS` | Yes | — | 3.6 |
| 0x10 | `BIND_REQUEST` | No | — | 6.3 |
| 0x11 | `AUTH_CHALLENGE` | No | — | 6.4 |
| 0x12 | `AUTH_PROVE` | No | — | 6.4 |
| 0x13 | `UNBIND` | Yes | (`ADMIN` for other bindings) | 6.7 |
| 0x14 | `END_SESSION` | Yes | — | 6.7 |
| 0x15 | `GRANT_ACCESS` | Yes | `STORAGE` | 6.9 |
| 0x20 | `START_RECORDING` | Yes | `RECORD` | 5.1 |
| 0x21 | `STOP_RECORDING` | Yes | `RECORD` | 5.2 |
| 0x22 | `SET_STREAM_CONFIG` | Yes | `RECORD` | 5.3 |
| 0x23 | `SET_CAPTURE_POLICY` | Yes | `CONFIGURE` | 5.9 |
| 0x24 | `TIME_SYNC` | Yes | — | 5.9 |
| 0x30 | `ACK_COMMIT` | Yes | `STORAGE` or controller | 5.5 |
| 0x31 | `LIST_RECORDINGS` | Yes | `STORAGE` | 5.6 |
| 0x32 | `GET_RECORDING_INFO` | Yes | `STORAGE` | 5.6 |
| 0x33 | `FETCH` | Yes | `STORAGE` | 5.6 |
| 0x34 | `FETCH_CANCEL` | Yes | `STORAGE` | 5.6 |
| 0x35 | `DELETE_RECORDING` | Yes | `STORAGE` | 5.6 |
| 0x40 | `ACQUIRE_CONTROL` | Yes | `RECORD` | 5.7 |
| 0x41 | `RELEASE_CONTROL` | Yes | — | 5.7 |
| 0x50 | `GET_RECORDING_NOTICE` | Yes | — | 5.11 |
| 0x51 | `SET_RECORDING_NOTICE` | Yes | `CONFIGURE` | 5.11 |
| 0x52 | `WRITE_NOTICE_AUDIO` | Yes | `CONFIGURE` | 5.11 |
| 0x53–0x5F | Reserved: translation playback and uplink injection | | | 1.x |
| 0x60 | `GET_NOISE_CONTROL` | Yes | — | 3.10 |
| 0x61 | `SET_NOISE_CONTROL` | Yes | — | 3.10 |
| 0x62 | `ANC_MEASURE` | Yes | `RECORD`, `STORAGE` | 3.13 |
| 0x63 | `ANC_LOAD` | Yes | `CONFIGURE` | 3.13 |
| 0x62–0x6F | Reserved: noise control and ANC extensions | | | 1.x |
| 0x70 | `GET_SETTINGS` | Yes | — | 3.11 |
| 0x71 | `SET_SETTING` | Yes | `CONFIGURE` | 3.11 |
| 0x72 | `DEVICE_ACTION` | Yes | `CONFIGURE` / `ADMIN` | 3.12 |
| 0x7F | `VENDOR` | Yes | — | 3.8 |

All other values are reserved.

## 7.4 Events

| Value | Name | Section |
|---|---|---|
| 0x80 | `CALL_STATE` | 5.10 |
| 0x81 | `RECORDING_STATE` | 5.10 |
| 0x82 | `SEGMENT_STARTED` | 4.4 |
| 0x83 | `SEGMENT_ENDED` | 4.4 |
| 0x84 | `BUFFER_STATE` | 5.10 |
| 0x85 | `STORAGE_STATE` | 5.10 |
| 0x86 | `FETCH_DONE` | 5.10 |
| 0x87 | `BIND_RESULT` | 6.3 |
| 0x88 | `CONTROL_CHANGED` | 5.10 |
| 0x89 | `SESSION_ENDED` | 6.7 |
| 0x8A | `NOISE_STATE` | 3.10 |
| 0x8B | `NOTICE_STATE` | 5.11 |
| 0x8C | `CALL_NUMBER` | 5.12 |
| 0x8D | `SETTING_CHANGED` | 3.11 |
| 0x8E | `DEVICE_STATE` | 3.12 |
| 0x8F | `CAPTURE_POLICY` | 5.9 |
| 0xFE | `VENDOR_EVENT` | 3.8 |

## 7.5 TLV types

Type numbers are 7 bits (bit 7 is the critical flag `C`, see 3.2).

| Value | Name | Value format | Used in |
|---|---|---|---|
| 0x01 | `CLIENT_NAME` | str ≤ 32 | HELLO, BIND_REQUEST |
| 0x02 | `MODEL` | str | GET_CAPABILITIES |
| 0x03 | `FW_VERSION` | str | GET_CAPABILITIES |
| 0x04 | `SDK_VERSION` | u8, u8, u16 | GET_CAPABILITIES |
| 0x05 | `VENDOR_ID` | u16 | GET_CAPABILITIES |
| 0x06 | `CHIP` | str | GET_CAPABILITIES |
| 0x07 | `CODEC_CAP` | 7 bytes, repeatable | GET_CAPABILITIES |
| 0x08 | `BUFFER_CAP` | 3 × u32 | GET_CAPABILITIES |
| 0x09 | `BIND_SLOTS` | u8 | GET_CAPABILITIES |
| 0x0A | `TIER` | u8 | GET_CAPABILITIES |
| 0x0B | `LINK_BUDGET` | u16, u16 | GET_CAPABILITIES |
| 0x0C | `NOISE_CAP` | u8, u8, u8 | GET_CAPABILITIES |
| 0x0D | `NOTICE_CAP` | u8, u16 | GET_CAPABILITIES |
| 0x0E | `SETTING_CAP` | u8 and the offer, repeatable | GET_CAPABILITIES |
| 0x0F | `ACTION_CAP` | u8, u8 | GET_CAPABILITIES |
| 0x10 | `CALL_STATE` | 3 bytes | GET_STATUS |
| 0x11 | `RECORDING_STATE` | 7 bytes | GET_STATUS |
| 0x12 | `BUFFER_STATE` | 6 bytes | GET_STATUS |
| 0x13 | `STORAGE_FREE` | u32 | GET_STATUS |
| 0x14 | `BATTERY` | u8 | GET_STATUS |
| 0x15 | `CONTROLLER` | u8 | GET_STATUS |
| 0x16 | `STORAGE_LOST` | u32 | GET_STATUS |
| 0x17 | `DEVICE_STATE` | 6 bytes | GET_STATUS |
| 0x18 | `CAPTURE_POLICY` | u8, u8 | GET_STATUS |
| 0x19 | `BRAND` | str | GET_CAPABILITIES |
| 0x20 | `ACK_RANGE` | u8, u32, u32, repeatable | ACK_COMMIT |
| 0x21 | `RETAINED` | u8, u32, u32, repeatable | GET_RECORDING_INFO |
| 0x22 | `CALL_NUMBER` | u8, 1–24 bytes | GET_RECORDING_INFO |
| 0x7F | Reserved (extended type) | | |

## 7.6 Status codes

| Value | Name | Meaning |
|---|---|---|
| 0x00 | `OK` | Success |
| 0x01 | `ACCEPTED` | Accepted; the result follows asynchronously as an event |
| 0x10 | `UNKNOWN_OPCODE` | Unknown opcode |
| 0x11 | `INVALID_PARAM` | Parameter or format error |
| 0x12 | `UNSUPPORTED` | Unsupported feature or critical TLV (body: the TLV type byte) |
| 0x13 | `UNSUPPORTED_VERSION` | No common protocol major version |
| 0x14 | `BAD_STATE` | Not allowed in the current state |
| 0x15 | `BUSY` | Temporarily unable to process; retry later |
| 0x16 | `NO_RESOURCES` | Insufficient resources |
| 0x17 | `NO_SUPPORTED_CONFIG` | No feasible configuration in the preference list |
| 0x20 | `NOT_AUTHENTICATED` | A session is required |
| 0x21 | `NOT_PERMITTED` | The session lacks the permission |
| 0x22 | `AUTH_FAILED` | Authentication or request authentication failed |
| 0x23 | `BIND_REJECTED` | User rejected or did not confirm in time |
| 0x24 | `NO_BINDING_SLOT` | All binding slots in use |
| 0x30 | `NOT_FOUND` | Recording does not exist (or is not accessible) |
| 0x31 | `STORAGE_FULL` | Storage full |
| 0x32 | `CAPTURE_UNAVAILABLE` | Capture currently impossible (e.g. audio not on the earphone) |
| 0x33 | `CONTROLLED_BY_OTHER` | Another session holds control |
| 0x34 | `CANCELLED` | Cancelled |
| 0x7F | `INTERNAL_ERROR` | Internal device error |
| 0x80–0xFE | Vendor-defined | |

## 7.7 Capability bits (`features`, u32)

| Bit | Name | Meaning |
|---|---|---|
| 0 | `CALL_UPLINK` | Can capture the uplink |
| 1 | `CALL_DOWNLINK` | Can capture the downlink |
| 2 | `CALL_DUAL` | Can capture uplink and downlink separately at the same time (dual-track) |
| 3 | `CALL_MIX` | Can produce a mix |
| 4 | `AMBIENT` | Can record the microphone outside calls |
| 5 | `SPOOL` | Supports `SPOOL` retention (released after acknowledgement) |
| 6 | `OFFLINE` | Supports `ARCHIVE` and recording without a client |
| 7 | `AUTO_CAPTURE` | Supports the automatic call recording policy |
| 8 | `TIME_ANCHOR` | Provides device time anchors |
| 9 | `COC` | Supports L2CAP CoC |
| 10 | `MULTI_SESSION` | Supports several concurrent sessions |
| 11 | `SPOOL_VOLATILE` | The `SPOOL` retention buffer is RAM only and is lost on power-off or restart (5.4) |
| 12 | `CALL_NUMBER` | Reports the number of the other party (5.12) |
| 13 | `SETTINGS` | Device settings (3.11) |
| 14 | `DEVICE_STATE` | Reports battery, charging, wearing and case of each part (3.12) |
| 16–17 | Reserved | Translation playback, uplink injection (1.x) |
| 18 | `NOISE_CONTROL` | Noise control: at least one of ANC, transparency or uplink noise reduction (3.10) |
| 19 | `ANC_DEBUG` | ANC debugging, development firmware only (3.13) |
| 20 | `RECORDING_NOTICE` | Call recording notice (5.11) |

All other bits are reserved.

## 7.8 Permission bits

See 6.7: 0 `RECORD`, 1 `STORAGE`, 2 `CONFIGURE`, 3 `ADMIN`.

## 7.9 Codecs

| Value | Name | Standard | Notes |
|---|---|---|---|
| 0x01 | `PCM` | Yes | Debugging only |
| 0x02 | `IMA_ADPCM` | Yes | General low-complexity codec |
| 0x03 | `MSBC` | Yes | Usually passthrough |
| 0x04 | `CVSD` | Yes | Usually passthrough |
| 0x05 | `OPUS` | Yes | |
| 0x06 | `SPEEX` | Yes | Built into some chips |
| 0x07 | `LC3` | No | Reserved: MUST NOT be used until the licensing review is complete |
| 0x80–0xFE | Vendor-defined | No | The device MUST also offer at least one standard codec |

Clients MUST decode all standard codecs.

## 7.10 Sample rate codes

| Code | Sample rate |
|---|---|
| 0 | 8000 Hz |
| 1 | 12000 Hz |
| 2 | 16000 Hz |
| 3 | 24000 Hz |
| 4 | 32000 Hz |
| 5 | 48000 Hz |

## 7.11 Track layouts, sources and frame durations

| Layout code | Name | Source code | Name | Duration code | Frame duration |
|---|---|---|---|---|---|
| 0 | `UPLINK` | 1 | Uplink | 0 | 7.5 ms |
| 1 | `DOWNLINK` | 2 | Downlink | 1 | 10 ms |
| 2 | `DUAL` | 3 | Mix | 2 | 20 ms |
| 3 | `MIX` | 4 | Ambient | 3 | 40 ms |
| 4 | `AMBIENT` | 5 | Reference microphone | 4 | 60 ms |
| 5 | `ANC_MEASURE` | 6 | Error microphone | | |

## 7.12 Gap reasons (4 bits)

| Value | Name | Meaning |
|---|---|---|
| 0 | `UNKNOWN` | Reason unknown |
| 1 | `OVERFLOW` | Device RAM buffer (send buffer or RAM retention buffer) full |
| 2 | `LINK` | No client connected (`LIVE` retention) |
| 3 | `CONGESTION` | Link congested; dropped to protect the call |
| 4 | `CAPTURE_ERROR` | Capture or encoding error |
| 5 | `TWS_SWITCH` | Not captured during an earbud role switch, or captured by the other earbud (5.8); may be recovered |
| 6 | `PAUSED` | Paused by the user on the device |
| 7 | `STORAGE_FULL` | Storage full |
| 8 | `SOURCE_LOSS` | Frame lost on the call link over the air (passthrough) |
| 9 | `NOT_RETAINED` | No longer stored on the device (catch-up) |
| 10–15 | Reserved | |

## 7.13 Segment start reasons

| Value | Name |
|---|---|
| 0 | `RECORDING_START` |
| 1 | `CALL_START` |
| 2 | `DOWNGRADE` |
| 3 | `CLIENT_REQUEST` |
| 4 | `ROUTE_RETURN` (audio back on the earphone) |
| 5 | `SCO_CODEC_CHANGE` |
| 6 | `TWS_SWITCH` |
| 7 | `DEVICE_RESTART` |

## 7.14 Segment end reasons

| Value | Name |
|---|---|
| 0 | `RECORDING_STOP` |
| 1 | `CALL_END` |
| 2 | `CONFIG_CHANGE` |
| 3 | `ROUTE_AWAY` (audio left the earphone) |
| 4 | `SCO_CODEC_CHANGE` |
| 5 | `CAPTURE_LOST` |
| 6 | `TWS_SWITCH` |
| 7 | `STORAGE_FULL` |
| 8 | `POWER` |

## 7.15 Recording state reasons

| Value | Name |
|---|---|
| 0 | `CLIENT` |
| 1 | `CALL_START` |
| 2 | `CALL_END` |
| 3 | `AUTO_POLICY` |
| 4 | `STORAGE_FULL` |
| 5 | `NO_CONTROLLER_TIMEOUT` |
| 6 | `POWER` |
| 7 | `ERROR` |
| 8 | `DEVICE_LOCAL` (user action on the device) |

## 7.16 Settings

| Value | Name | Meaning |
|---|---|---|
| 1 | `EQ_PRESET` | Equalizer: preset |
| 2 | `EQ_CUSTOM` | Equalizer: own gains |
| 3 | `KEYS` | Functions of taps and presses |
| 4 | `WEAR_DETECTION` | Pause when taken off |
| 5 | `LOW_LATENCY` | Low latency |
| 6 | `MULTIPOINT` | Two devices at a time |
| 7 | `AUTO_OFF` | Switch off when not used |
| 8 | `PROMPT_VOLUME` | Volume of voice prompts |
| 9 | `PROMPT_LANGUAGE` | Language of voice prompts |
| 10 | `NAME` | Bluetooth name |

All other values are reserved. Functions of a single vendor use 3.8.

## 7.17 Equalizer presets

| Value | Name | Meaning |
|---|---|---|
| 0 | `DEFAULT` | As tuned by the maker |
| 1 | `BASS` | More bass |
| 2 | `TREBLE` | More treble |
| 3 | `VOCAL` | Voice |
| 4 | `POP` | Pop |
| 5 | `ROCK` | Rock |
| 6 | `CLASSICAL` | Classical |
| 7 | `JAZZ` | Jazz |
| 8 | `ELECTRONIC` | Electronic |
| 255 | `CUSTOM` | The gains of `EQ_CUSTOM` |

## 7.18 Gestures (bits)

| Bit | Name | Meaning |
|---|---|---|
| 0 | `TAP` | One tap or press |
| 1 | `DOUBLE_TAP` | Two |
| 2 | `TRIPLE_TAP` | Three |
| 3 | `LONG_PRESS` | Held |
| 4 | `SWIPE_UP` | Swipe up |
| 5 | `SWIPE_DOWN` | Swipe down |

## 7.19 Key functions

| Value | Name | Meaning |
|---|---|---|
| 0 | `NONE` | Nothing |
| 1 | `PLAY_PAUSE` | Play or pause |
| 2 | `NEXT` | Next track |
| 3 | `PREVIOUS` | Previous track |
| 4 | `VOLUME_UP` | Louder |
| 5 | `VOLUME_DOWN` | Quieter |
| 6 | `ASSISTANT` | Voice assistant of the phone |
| 7 | `LISTEN_MODE` | Next listening mode (3.10) |
| 8 | `LOW_LATENCY` | Low latency on or off |
| 9 | `RECORD` | Start or stop a recording |

Values up to 31.

## 7.20 Device actions

| Value | Name | Meaning |
|---|---|---|
| 1 | `FIND` | Make a sound to be found |
| 2 | `FACTORY_RESET` | Factory reset |

Values up to 8.
