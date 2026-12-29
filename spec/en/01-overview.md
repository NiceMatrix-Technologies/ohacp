# 1. Overview and Conventions

> OHACP protocol 1.0 · Released 2026-12-29 · This specification is licensed under [CC BY 4.0](../LICENSE)
>
> This specification exists in [Chinese](../zh/01-overview.md) and [English](01-overview.md); both versions are equally authoritative. Any discrepancy between them is a specification defect: the registry and the test vectors prevail, and the text is corrected.

## 1.1 Scope

OHACP defines the application-layer protocol between an earphone (the **device**) and a phone app (the **client**) for:

- capturing call uplink (the user) and downlink (the remote party) audio, and optionally ambient microphone audio;
- live delivery, plus reliable catch-up when the device has storage;
- capability negotiation, recording control, binding and authentication.

OHACP does not replace or modify HFP, A2DP, LE Audio or any other standard link, and does not define a Bluetooth physical layer.

**Not in 1.0** (numbers are reserved in the registry; planned for 1.x): translation playback and uplink injection, several clients receiving audio at the same time.

## 1.2 Document structure

| Chapter | Content |
|---|---|
| [1 Overview](01-overview.md) | Scope, terminology, conventions, conformance, versioning |
| [2 Transport](02-transport.md) | GATT service, discovery, link packets and fragmentation, logical channels, flow control, BLE parameter guidance |
| [3 Control](03-control.md) | Control message format, TLV, handshake, capabilities, status, error handling |
| [4 Audio](04-audio.md) | Sources and tracks, codecs, segments, frame sequence numbers, audio messages, gaps, time alignment, downgrade |
| [5 Recording and sync](05-recording.md) | Recording lifecycle, retention modes, acknowledgement, catch-up, reconnection, time sync |
| [6 Security](06-security.md) | Threat model, binding, authentication, request authentication, audio encryption, permissions, recording access, privacy |
| [7 Registry](07-registry.md) | All assigned numbers: UUIDs, opcodes, events, TLVs, status codes, codecs, reason codes |
| [vectors/](../vectors/README.md) | Test vectors |

## 1.3 Terminology

| Term | Meaning |
|---|---|
| Device | An earphone implementing OHACP (single earbud, one TWS earbud, or a pair). |
| Logical device | What the user sees as "one pair of earphones". Both TWS earbuds share one `device_id`. |
| Client | A phone app implementing OHACP. Several clients on one phone may share one BLE link. |
| Session | Obtained by a client after successful authentication; identified by a 1-byte `session`; ends when the link drops. |
| Controller | The session that currently holds recording control (5.7). |
| Recording | One recording, identified by a device-assigned `recording_id`. |
| Segment | A part of a recording with continuous codec configuration and clock (4.4). |
| Track | One mono audio stream, e.g. uplink, downlink or mix. |
| Frame | One codec output unit, representing a fixed number of samples. |
| Frame sequence number | A per-track 32-bit frame counter starting at 0, continuous across segments (4.5). |
| Gap | A time range where audio should exist but does not; always carries a reason (4.7). |

## 1.4 Conventions

- **Requirement keywords**: MUST / MUST NOT are mandatory; SHOULD / SHOULD NOT are recommendations that require a reason to deviate; MAY is optional. (Chinese: 必须 / 不得 / 应 / 不应 / 可.)
- **Byte order**: all multi-byte integers are **little-endian**. The wire format is defined byte by byte; implementations MUST NOT rely on struct memory layout or bit fields.
- **Bit numbering**: bit 0 is the least significant bit.
- **Types**: `u8 u16 u32 u64` are unsigned integers; `bytes[n]` is n bytes; `str` is UTF-8 text without a terminating zero.
- **Reserved**: senders MUST set reserved fields to 0 and receivers MUST ignore them; reserved numbers MUST NOT be used.
- **Length checks**: receivers MUST validate lengths before reading any field. Malformed messages MUST be discarded (requests are answered with `INVALID_PARAM`) and MUST NOT cause crashes or out-of-bounds access.
- **Calculated versus measured**: throughput and resource figures in this specification are calculations or design targets, not measurements.

## 1.5 Design principles (normative)

1. **Calls come first.** A device's OHACP implementation MUST NOT block, delay or alter call audio; any resource shortage may only produce a recording gap.
2. **Report truthfully.** Missing audio MUST be reported as a gap and MUST NOT be disguised as silence; real silence MAY be marked separately (4.7).
3. **Declare measured capabilities.** A device MUST only declare capabilities that were tested to work reliably on the target firmware; a device that cannot reliably produce two tracks MUST NOT declare dual-track.
4. **Usable on low-end chips.** The mandatory parts are designed for low-end chips: small MTU works, RAM-only buffering works, and AES-128 is the only cryptographic primitive.
5. **Verify storage writes during calls.** A device that writes to non-volatile storage while a call is active (`SPOOL` to flash, `ARCHIVE`, automatic call recording) MUST first verify on the target firmware that call audio is not affected (method: test T5 in the repository's `docs/m0/`); a device that has not passed MUST NOT declare capabilities that require such writes.

## 1.6 Conformance

| Feature | Device | Client |
|---|---|---|
| GATT service, link packets, control channel (chapters 2, 3) | MUST | MUST |
| Binding, authentication, request authentication, audio encryption, recording access (chapter 6) | MUST | MUST |
| Live recording: segments, frames, gaps, POSITION metadata (chapter 4, 5.1–5.3) | MUST | MUST |
| At least one standard codec (7.9) | MUST | MUST decode **all** standard codecs |
| Reliable delivery: acknowledgement, listing, catch-up (5.4–5.6) | MAY (`SPOOL` capability) | MUST |
| Offline recording / automatic call recording | MAY (`OFFLINE`, `AUTO_CAPTURE`) | MUST |
| Time anchors (4.8) | SHOULD | MUST |
| L2CAP CoC bearer (2.7) | MAY | SHOULD |

Clients implement everything so they work with any conforming device; devices choose optional capabilities according to their resources.

A device that picks its configuration only when a recording starts and never changes it during the recording (the lowest tier, see ADR-0011 in the repository) MAY answer `SET_STREAM_CONFIG` (5.3) with `UNSUPPORTED` and does no automatic downgrade; when the link falls short it reports gaps as usual. A client that receives `UNSUPPORTED` stops asking for upgrades for the rest of the connection and SHOULD list configurations the link allows first when starting a recording.

## 1.7 Versioning

- The protocol version is `major.minor`; this specification is **1.0**, independent of the repository version.
- A major version change means an incompatible wire-format change; minor versions only add backward-compatible extensions (new opcodes, TLVs, capability bits). The published wire format, numbers and semantics no longer change.
- Feature availability is determined by **capability bits**, never inferred from the minor version.
- Version negotiation: 3.4.

## 1.8 Typical flow

```mermaid
sequenceDiagram
  participant A as Client
  participant D as Device
  A->>D: Connect BLE, read Info, subscribe to TX (encrypted link; system pairing if needed)
  A->>D: HELLO (version negotiation)
  D-->>A: HELLO response
  A->>D: GET_CAPABILITIES
  D-->>A: Capabilities
  Note over A,D: First use: BIND_REQUEST + physical confirmation on the earphone
  A->>D: AUTH_CHALLENGE / AUTH_PROVE
  D-->>A: session
  A->>D: START_RECORDING (codec preference list)
  D-->>A: recording_id
  D-->>A: CALL_STATE (call started)
  D-->>A: SEGMENT_STARTED (tracks and codecs)
  D-->>A: audio frames …… gap …… audio frames
  A->>D: ACK_COMMIT (with SPOOL capability)
  D-->>A: SEGMENT_ENDED / RECORDING_STATE
```
