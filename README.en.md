<div align="center">

# Open Hearable Audio Capture Platform (OHACP)

**An open platform that lets any Bluetooth earphone, low-cost TWS included, record both sides of a call, transcribe and translate.**

Open protocol · Portable C99 firmware SDK · Zero extra BOM · Open-source protocol and firmware

[中文](README.md) · [Architecture (zh)](docs/architecture.md) · [Contributing](CONTRIBUTING.md)

</div>

> **Status: early development.** The framework and protocol are under review; there is no production code yet. All resource figures below are design targets or calculations. Measurements will be published with the chip and firmware version they were taken on.

## Why

- **Phones cannot record calls.** iOS gives third-party apps no access to call audio, and recent Android versions block it too. The earphone, however, sits in the call path and sees both the uplink (you) and the downlink (the other party).
- **Every vendor has its own protocol.** Apps must integrate each chip vendor separately, and vendors must integrate each app separately.
- **Low-end earphones are left out.** Most "AI earphone" solutions need high-end chips, while most units shipped are low and mid range.

OHACP is one open protocol plus one portable SDK. An earphone implements it once and works with every app that supports OHACP.

## For chip vendors and brands

- **New features with zero BOM:** call recording, transcription, AI notes and translation through a firmware update.
- **Built for low-end chips:** reuse the mSBC / CVSD frames the chip already produces, or very cheap IMA ADPCM, with a RAM buffer of a few KiB (design target).
- **Calls come first:** a read-only tap on the call path; when buffers fill up, the recording gets a reported gap, never the call. Every feature can be compiled out.
- **Ready-made apps:** NiceNote and NiceRecorder are planned to be the first apps to support OHACP.
- **Simple integration:** add the source folders, one config header and a small set of platform functions; no Bluetooth stack changes.

## How it works

```text
 Phone ── HFP / LE Audio call (unchanged) ──▶ Earphone
                                               │ read-only tap: uplink + downlink
                                               ▼
                                      OHACP firmware SDK (C99)
                                               │ BLE GATT (optional L2CAP CoC)
                                               ▼
 App ◀── reassembly, gap detection, durable ACK, decoding (your own implementation, or the NiceMatrix app SDK)
```

## Capability tiers (compile estimates, to be measured on chips)

| Tier | Target | OHACP code | OHACP RAM | Features |
|---|---|---|---|---|
| Nano | low-end TWS | about 17–18.5 KiB | about 4.5 KiB (with audio queue) | live dual-track or mixed recording, native frames or ADPCM; binding, encryption, gaps reported |
| Lite | low-mid | about 30 KiB | about 16 KiB | + RAM retention (catch-up after drops), downgrade during a recording, time anchors |
| Standard | mid | about 42 KiB | about 40 KiB | + offline recording to flash, automatic call recording |
| Pro | high-end | as needed | as needed | + noise reduction, ANC, translation playback (planned) |

The numbers are compile-and-link estimates (-Os) of the example chip resources in `tools/ohacp-configure/presets/`, not chip measurements. Vendors do not have to pick a tier: [`tools/ohacp-configure`](tools/ohacp-configure/README.md) takes what the chip has left and selects the features that fit ([ADR-0012](docs/adr/0012-integration-options.md)).

## Chip support

JieLi and Bluetrum: due diligence in progress (M0). ESP32 (dual mode): planned open reference hardware. Airoha, BES, Qualcomm: planned. Actions, WuQi, Beken, Telink and others: open for contributors. See the [Chinese README](README.md#芯片支持) for the table.

## Quick start

```bash
git clone https://github.com/NiceMatrix-Technologies/ohacp.git
cd ohacp
tools/version/install_hooks.sh
cmake -S . -B build -G Ninja && cmake --build build && ctest --test-dir build
```

## Roadmap

Completed items are verified with a simulated earphone on a computer and with phones only; nothing runs on a real earphone chip yet.

- [x] **P0** Repository framework, versioning, architecture and ADRs
- [x] **P1** Protocol spec 1.0 draft (bearer, framing, capability negotiation, sessions, sync, security, recording storage) + test vectors; frozen after M0
- [x] **P2** `proto/` wire-format library, fuzzed
- [x] **P3** Firmware core: live recording, RAM / flash catch-up, offline recording, automatic call recording, Nano profile; end to end with a simulated earphone
- **P4** App SDKs: not open source, not in this repository
- [x] **P5** Integration options: vendors pick features by chip resources (`tools/ohacp-configure`); noise reduction and ANC join with P6
- [x] **P6** Noise reduction: suppressor, protocol (switching the chip's ANC / transparency, call uplink noise reduction), OpenANC engine for chips without ANC hardware; acoustic measurement to do; the tuning tool [OpenANC Designer](tools/openanc-designer/README.md) (desktop app, command line, debug channel) goes from measuring to export, tested with a simulated earphone only
- [x] **Call recording notice** ([ADR-0015](docs/adr/0015-call-recording-notice.md)): setting and audio kept on the earphone, the recording always comes first and the result is reported
- [x] **Earbud role switch** ([ADR-0017](docs/adr/0017-tws-role-switch.md)): when a call moves to the other earbud the same recording goes on there; bindings and settings are the same on both; verified on a pair of emulated earbuds, real earphones to do
- [x] **Number of the other party** ([ADR-0018](docs/adr/0018-call-number.md)): sent to the app encrypted with the recording when the earphone knows it; real earphones to do
- [x] **Settings, state and actions** ([ADR-0019](docs/adr/0019-device-settings.md)): equalizer, keys, wear detection, battery levels, find, factory reset, for any app that supports the protocol; real earphones to do
- [x] **Conformance tests** ([`tools/conformance`](tools/conformance/README.md)): a test program written from the specification alone checks whether any earphone follows the protocol; every variant of the emulated earphone passes, real earphones to do
- [ ] **M0** Chip measurements: BLE throughput during calls, free resources, capture points, flash writes during calls, see [`docs/m0/`](docs/m0/) (waiting for boards)
- [ ] **Firmware update**: on one development board first, then in the specification (after M0)
- [ ] **P7** ESP32 reference hardware, JieLi and Bluetrum ports (after M0)
- [ ] **P8** Live translation: text → translated playback → uplink injection

## Contributing

We especially need measurements from real earphones (BLE throughput during calls, free RAM), chip ports and low-complexity audio coding. Read [CONTRIBUTING.md](CONTRIBUTING.md); report security issues as described in [SECURITY.md](SECURITY.md).

## Privacy

Recording requires explicit user consent and a visible indicator; nothing is uploaded by default; call recording must follow local law and participant consent rules.

## License

- **Earphone-side code** (`proto/`, `codec/`, `firmware/`, `dsp/` and the vendor tools): [Apache License 2.0](LICENSE). Free for commercial products, including closed-source static linking into production firmware; includes a contributor patent grant.
- **Protocol specification** (`spec/`): [CC BY 4.0](spec/LICENSE). Anyone may implement it independently; NiceMatrix will publish a royalty-free patent non-assertion commitment ([draft](docs/legal/patent-commitment.md), effective after legal review).
- **App SDKs** (iOS / Android / Flutter): not open source and not in this repository; use requires a separate agreement with NiceMatrix ([ADR-0016](docs/adr/0016-app-sdk-closed-source.md)). Any app may implement the protocol independently from the open specification.
- **Names and compatibility marks:** see the [trademark policy draft](docs/legal/trademark-policy.md).

---

Started and maintained by [NiceMatrix Technologies](https://github.com/NiceMatrix-Technologies).
