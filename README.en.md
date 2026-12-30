<div align="center">

# OHACP: open-source call recording for Bluetooth earphones

Record both sides of a call on the earphone and stream them to your phone as you talk, ready for real-time transcription and translation

开源蓝牙耳机通话录音，可用来开发实时转写和实时翻译

[![CI](https://github.com/NiceMatrix-Technologies/ohacp/actions/workflows/ci.yml/badge.svg)](https://github.com/NiceMatrix-Technologies/ohacp/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/NiceMatrix-Technologies/ohacp)](https://github.com/NiceMatrix-Technologies/ohacp/releases/latest)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue)](LICENSE)
![C99](https://img.shields.io/badge/C-C99-555)

[中文](README.md) · [Quick start](#quick-start) · [Transcription and translation](#real-time-transcription-and-translation) · [Firmware](#add-it-to-your-firmware) · [Work with us](#companion-app-and-mass-production) · [Protocol](spec/README.md) · [FAQ](#faq)

</div>

Recording a call from a phone app is hard. iPhone gives third-party apps no access to call audio, and Android has been strict about it since Android 10. But when you take a call on Bluetooth earphones, both voices go through the earphones. OHACP records there. It keeps your voice and the other person's apart and streams both to an app on your phone during the call.

The app can save the audio as a recording, feed it to speech recognition for real-time transcription, and add translation on top of that.

This repository contains the protocol specification, a firmware SDK in C99 and the test tools. Earphone makers can use it to add call recording to their products, and app developers can use the protocol to connect to those earphones. OHACP stands for Open Hearable Audio Capture Platform.

## Highlights

- Recording happens on the earphone, so it doesn't depend on the phone allowing call recording. It works with both iPhone and Android.
- You and the other person are on separate tracks, so a transcript never has to guess who is speaking.
- Audio is sent during the call, in batches of at most 100 ms, which makes real-time transcription and translation possible.
- The call always comes first. If the earphone can't keep up, the recording misses a moment and the call carries on. The app is told exactly what is missing.
- It fits low-cost earphone chips. The smallest configuration needs about 18 KiB of code space and 4.5 KiB of RAM ([compile estimate](#footprint)), and no extra hardware.
- The protocol is open. Add it to an earphone once and every app that supports OHACP can use it.
- The firmware is Apache-2.0. You can ship it in commercial products for free and keep your own firmware source private.

## Call recording

- Recording can start by itself when a call connects and stop when it ends.
- Save two tracks or mix them into one.
- If Bluetooth drops during a call, the audio waits on the earphone and is sent after reconnecting. With enough flash, the earphone can also record while the app isn't connected.
- When the call moves from one earbud to the other, the same recording carries on.
- The earphone can play a notice at the start so the other person knows the call is being recorded.
- If the earphone knows the other person's number, it is passed on with the recording.
- Recordings are encrypted in transit, and a new app has to be confirmed with a button on the earphone.

The SDK also covers call noise reduction, active noise cancellation (ANC) and everyday earphone features such as battery level, equalizer, buttons and find my earphone. ANC can be tuned with the desktop tool [OpenANC Designer](tools/openanc-designer/README.md).

## Real-time transcription and translation

```mermaid
flowchart LR
  A[Call] --> B[Earphone<br/>OHACP firmware]
  B -->|your voice| C[Phone app]
  B -->|the other person| C
  C --> D[Save the recording]
  C --> E[Speech recognition<br/>live transcript]
  E --> F[Translation<br/>live captions]
```

OHACP delivers the call audio to your app in real time. Speech recognition and translation run in the app, with whichever cloud service or on-device model you prefer.

Some details that help when building this:

- The two voices arrive separately, so each can have its own recognition language. If you speak English and the other person speaks Chinese, recognize each track in its own language and skip language detection.
- Audio is usually mono at 8 kHz or 16 kHz. Every frame is numbered, so you always know which ones are missing.
- Whether both tracks fit in real time depends on how much Bluetooth bandwidth is left during the call. With ADPCM at 8 kHz, two tracks need about 68 kbit/s and a single mixed track about 34 kbit/s (calculated). When bandwidth runs short, the earphone switches to a lighter format from the list your app provides.
- If buffering is enabled on the earphone, audio that couldn't be sent in time follows later. You can show live captions during the call, then transcribe the completed recording again for a better transcript.

Protocol 1.0 carries audio from the earphone to the phone only, so translations can be shown on the phone. Playing translated speech in the earphone, or to the other person, is something you would have to build yourself.

## Quick start

You can try it without an earphone or a development board. These commands run a simulated earphone on your computer and take it through binding, calls, recording, disconnects and catch-up:

```bash
git clone https://github.com/NiceMatrix-Technologies/ohacp.git
cd ohacp
cmake -S . -B build && cmake --build build --target ohacp-periph-pipe
python3 tools/conformance/ohacp_conformance.py --lang en \
  --pipe "build/tools/ohacp-periph/ohacp-periph-pipe --spool-bytes 65000 --flash-kib 1024 --tws"
```

You need CMake 3.20 or later, gcc or clang, and Python 3.10 or later.

For app development, [`ohacp-periph`](tools/ohacp-periph/README.md) lets a Mac act as a Bluetooth earphone that a real phone can connect to. The protocol is described in [`spec/`](spec/README.md), and you can use the C code in [`proto/`](proto/README.md) to parse packets.

## Add it to your firmware

1. Tell [`ohacp-configure`](tools/ohacp-configure/README.md) how much space your chip has left. It picks the features that fit and writes a config header.
2. Add the source files from `proto/`, `codec/` and `firmware/` to your firmware project.
3. Implement a few callbacks (random numbers, storage, button confirmation) and hook up Bluetooth and call events:

```c
#include "ohacp/ohacp_dev.h"
#include "ohacp/ohacp_registry.h"

static ohacp_dev_t dev;   /* all state lives here, no malloc */

/* Boot */
ohacp_dev_init(&dev, &cfg, &port);

/* Bluetooth: data received, ready to send, periodic tick */
ohacp_dev_on_rx(&dev, data, len);
while ((n = ohacp_dev_tx_next(&dev, packet, sizeof packet)) > 0) ble_notify(packet, n);
ohacp_dev_poll(&dev);

/* A call connects, then audio from both sides comes in */
ohacp_dev_set_call_state(&dev, OHACP_CALL_ACTIVE, OHACP_ROUTE_DEVICE, OHACP_SCO_MSBC);
ohacp_dev_capture_pcm(&dev, OHACP_SOURCE_UPLINK, mic_pcm, samples, time_us);
ohacp_dev_capture_pcm(&dev, OHACP_SOURCE_DOWNLINK, speaker_pcm, samples, time_us);
```

Your existing call, music and pairing code stays as it is. Recording uses its own Bluetooth LE service and needs no MFi certification on iPhone. The [firmware guide](firmware/README.md) (in Chinese) has the full steps. When you're done, check the result with the [conformance tests](tools/conformance/README.md).

### Footprint

| Configuration | Code | RAM | Features |
|---|---|---|---|
| Nano | about 18 KiB | about 4.5 KiB | live call recording, binding, encryption |
| Lite | about 31 KiB | about 16 KiB | adds catch-up after disconnects |
| Standard | about 46 KiB | about 40 KiB | adds offline recording, automatic recording, caller number |
| Pro | about 47 KiB | about 82 KiB | adds earphone management, recording notice, call noise reduction |

These are compile estimates from `ohacp-configure` for four example configurations, not measurements on a chip. Nano is calculated for Cortex-M0+, Lite and Standard for RISC-V, and Pro for Cortex-M4.

### Which chips does it run on?

The SDK is standard C99 and isn't tied to one vendor. We designed it mainly for low-cost earphone chips such as those from JieLi and Bluetrum. It can also be ported to BES, Airoha, Qualcomm, ESP32 and other platforms.

There is no ready-made chip port in the repository yet. We have tested with simulated earphones and real phones, but **not on a real earphone chip**, so please run the [measurement steps](docs/m0/README.md) (in Chinese) on your own chip before mass production. If you are working on a port, [open an issue](https://github.com/NiceMatrix-Technologies/ohacp/issues/new/choose) and let us know.

## Companion app and mass production

Our companion phone app is already finished. If you make earphones or chip solutions and are interested, get in touch and we will work with you to test your hardware with the app. Once that is done, your earphones are ready to ship, and you don't need to develop an app of your own.

Visit our website at [www.nicematrix.ca](https://www.nicematrix.ca), or send your proposal through the [contact form](https://www.nicematrix.ca/contact-us/).

## FAQ

### Will it work with the Bluetooth earphones I have?

Only if the manufacturer has added OHACP to the firmware. You can't install it yourself on earphones you bought, but you can suggest this project to the manufacturer.

### Can't the iPhone record calls already?

Since iOS 18.1 the built-in Phone app can, in some regions. Third-party apps still get no call audio. Recording on the earphone avoids that limit, and the audio can go to your own app for transcription and translation.

### Does it record WhatsApp, WeChat or online meetings?

Yes, as long as the audio uses the Bluetooth call link. To the earphone, an internet call looks the same as a phone call.

### Does it affect call quality?

The SDK only reads the call audio. It doesn't change it and never makes the call wait. How a particular chip behaves still has to be tested.

### Is call recording legal?

That depends on where you are. Many places require the other person's consent. If you build a product, let users decide whether to record, make it obvious when recording is on, and follow local law.

## Documentation

| Content | Where |
|---|---|
| Protocol specification (English, Chinese) and test vectors | [`spec/`](spec/README.md) |
| Firmware SDK guide (Chinese) | [`firmware/`](firmware/README.md) |
| Audio codecs | [`codec/`](codec/README.md) |
| Call noise reduction and ANC | [`dsp/`](dsp/README.md) |
| Simulated earphone, conformance tests, configuration tool | [`tools/`](tools/README.md) |
| Architecture and design decisions (Chinese) | [`docs/architecture.md`](docs/architecture.md), [`docs/adr/`](docs/adr/README.md) |

## Contributing

Code, chip ports and measurements are all welcome. Please read the [contributing guide](CONTRIBUTING.md) before you start. Questions can go to [Discussions](https://github.com/NiceMatrix-Technologies/ohacp/discussions). Please report security issues privately as described in [SECURITY.md](SECURITY.md).

## License

The code is licensed under [Apache License 2.0](LICENSE) and the protocol specification (`spec/`) under [CC BY 4.0](spec/LICENSE). Anyone may write their own implementation from the specification.

NiceMatrix also has app SDKs for iOS, Android and Flutter. They are not open source and not part of this repository; contact [NiceMatrix Technologies](https://www.nicematrix.ca) if you need them.
