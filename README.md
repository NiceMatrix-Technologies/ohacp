<div align="center">

# OHACP：开源蓝牙耳机通话录音

在耳机里录下通话双方的声音，边打边传到手机，可以在此基础上开发实时转写和实时翻译

Open-source call recording for Bluetooth earphones, with live audio for real-time transcription and translation

[![CI](https://github.com/NiceMatrix-Technologies/ohacp/actions/workflows/ci.yml/badge.svg)](https://github.com/NiceMatrix-Technologies/ohacp/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/NiceMatrix-Technologies/ohacp)](https://github.com/NiceMatrix-Technologies/ohacp/releases/latest)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue)](LICENSE)
![C99](https://img.shields.io/badge/C-C99-555)

[English](README.en.md) · [快速开始](#快速开始) · [实时转写和翻译](#实时转写和实时翻译) · [接入固件](#接入耳机固件) · [量产合作](#配套-app-和量产合作) · [协议规范](spec/README.md) · [常见问题](#常见问题)

</div>

手机上的 App 很难录到通话：iPhone 不向第三方 App 开放通话声音，安卓从 Android 10 起也限制得很严。不过用蓝牙耳机打电话时，双方说的话都要经过耳机。OHACP 就在耳机里录音，把你和对方的声音分开录下来，通话过程中就传给手机 App。

App 拿到声音后可以直接存成录音，也可以接上语音识别做实时转写，再接上翻译做实时翻译。

仓库里有协议规范、耳机固件 SDK（C99）和测试工具。做耳机的品牌和方案商可以用它给耳机加上通话录音，App 开发者可以按协议连接这些耳机。OHACP 是 Open Hearable Audio Capture Platform 的缩写。

> **English:** OHACP is an open protocol and firmware SDK for recording calls on Bluetooth earphones. Both sides of the call are streamed to an iPhone or Android app while you talk, so you can build real-time transcription and translation on top. [Read the English README](README.en.md).

## 特点

- 录音在耳机里完成，不需要手机系统开放通话录音权限，iPhone 和安卓都适用。
- 你和对方各录一条音轨，转写时不用再分辨是谁在说话。
- 通话时就开始传声音，最多攒 100 毫秒发一次，能用来做实时转写和实时翻译。
- 打电话优先。耳机忙不过来时只会少录一段，不会卡住通话，少了哪一段 App 也能知道。
- 低成本耳机芯片也放得下，最小配置约需 18 KiB 代码空间和 4.5 KiB 内存（[编译估算](#资源占用)），不用加硬件。
- 协议公开。耳机接入一次，所有支持 OHACP 的 App 都能用。
- 固件代码采用 Apache-2.0 许可证，可以免费用在商业产品里，不用公开自己的固件源码。

## 通话录音

- 电话接通后自动开始录，挂断后自动停。
- 可以录成两条音轨，也可以混成一条。
- 通话中蓝牙断了，声音先存在耳机里，连上后再补传。耳机有足够的 Flash 时，App 没连接也能录。
- 通话从一只耳机换到另一只，录音会接着录，还是同一条。
- 开始录音时可以播放提示音，告诉对方正在录音。
- 耳机能拿到对方号码时，会和录音一起交给 App。
- 录音加密传输。新的 App 要连接耳机，需要在耳机上按键确认。

SDK 里还有通话降噪、主动降噪（ANC），以及电量、均衡器、按键、查找耳机这些常用的耳机管理功能。主动降噪可以用桌面工具 [OpenANC Designer](tools/openanc-designer/README.md) 调试。

## 实时转写和实时翻译

```mermaid
flowchart LR
  A[通话] --> B[耳机<br/>OHACP 固件]
  B -->|自己的声音| C[手机 App]
  B -->|对方的声音| C
  C --> D[保存录音]
  C --> E[语音识别<br/>实时转写]
  E --> F[翻译<br/>实时字幕]
```

OHACP 负责把通话声音实时送到 App。语音识别和翻译在 App 里做，用哪家的服务、云端还是本地模型，都由你决定。

几点对开发有用的信息：

- 双方的声音是分开的，可以各设各的识别语言。比如你说中文、对方说英文，两路分别识别就行，不用先检测语种。
- 音频通常是 8 kHz 或 16 kHz 单声道。每帧都有序号，丢了哪几帧一查就知道。
- 能不能实时传两条音轨，要看通话时还剩多少蓝牙带宽。以 ADPCM 编码、8 kHz 采样为例，两条音轨约需 68 kbit/s，混成一条约需 34 kbit/s（计算值）。带宽不够时，耳机会按 App 给的顺序换成更省带宽的格式。
- 耳机开了缓存时，通话中没来得及传的声音会在之后补上。可以先显示实时字幕，等录音补齐后再转写一遍，得到更准的文字稿。

协议 1.0 只传耳机到手机这个方向的声音，译文可以显示在手机上。要在耳机里播放译音，或者让对方听到译音，需要自己另外实现。

## 快速开始

没有耳机和开发板也能试。下面的命令会在电脑上运行一只模拟耳机，把绑定、通话、录音、断线和补传都走一遍：

```bash
git clone https://github.com/NiceMatrix-Technologies/ohacp.git
cd ohacp
cmake -S . -B build && cmake --build build --target ohacp-periph-pipe
python3 tools/conformance/ohacp_conformance.py --lang zh \
  --pipe "build/tools/ohacp-periph/ohacp-periph-pipe --spool-bytes 65000 --flash-kib 1024 --tws"
```

需要 CMake 3.20 以上、gcc 或 clang，以及 Python 3.10 以上。

开发 App 时，可以用 [`ohacp-periph`](tools/ohacp-periph/README.md) 让 Mac 充当一只蓝牙耳机，再用真手机去连。协议见 [`spec/`](spec/README.md)，解析数据包可以直接用 [`proto/`](proto/README.md) 里的 C 代码。

## 接入耳机固件

1. 把芯片还剩多少空间告诉 [`ohacp-configure`](tools/ohacp-configure/README.md)，它会选出放得下的功能，生成配置头文件。
2. 把 `proto/`、`codec/`、`firmware/` 的源文件加进固件工程。
3. 实现随机数、存储、按键确认等几个回调，再接上蓝牙和通话事件：

```c
#include "ohacp/ohacp_dev.h"
#include "ohacp/ohacp_registry.h"

static ohacp_dev_t dev;   /* 所有状态都在这里，不使用 malloc */

/* 开机 */
ohacp_dev_init(&dev, &cfg, &port);

/* 蓝牙：收到数据、可以发送、定时 */
ohacp_dev_on_rx(&dev, data, len);
while ((n = ohacp_dev_tx_next(&dev, packet, sizeof packet)) > 0) ble_notify(packet, n);
ohacp_dev_poll(&dev);

/* 通话接通，之后送入双方的声音 */
ohacp_dev_set_call_state(&dev, OHACP_CALL_ACTIVE, OHACP_ROUTE_DEVICE, OHACP_SCO_MSBC);
ohacp_dev_capture_pcm(&dev, OHACP_SOURCE_UPLINK, mic_pcm, samples, time_us);
ohacp_dev_capture_pcm(&dev, OHACP_SOURCE_DOWNLINK, speaker_pcm, samples, time_us);
```

原来的通话、音乐和配对都不用改，录音走单独的低功耗蓝牙（BLE）服务，iPhone 上也不需要 MFi 认证。详细步骤见[固件文档](firmware/README.md)，接好后用[一致性测试](tools/conformance/README.md)检查。

### 资源占用

| 配置 | 代码 | 内存 | 功能 |
|---|---|---|---|
| Nano | 约 18 KiB | 约 4.5 KiB | 实时通话录音、绑定、加密 |
| Lite | 约 31 KiB | 约 16 KiB | 增加断线补传 |
| Standard | 约 46 KiB | 约 40 KiB | 增加离线录音、自动录音、对方号码 |
| Pro | 约 47 KiB | 约 82 KiB | 增加耳机管理、录音提示音、通话降噪 |

这是 `ohacp-configure` 按四组示例配置算出的编译估算，不是芯片实测。Nano 按 Cortex-M0+ 计算，Lite 和 Standard 按 RISC-V，Pro 按 Cortex-M4。

### 支持哪些芯片

SDK 用标准 C99 编写，不依赖某一家的芯片。设计时主要考虑杰理（JieLi）、中科蓝讯（Bluetrum）这类中低成本的耳机芯片，恒玄（BES）、达发（Airoha）、高通（Qualcomm）、乐鑫 ESP32 等平台也可以移植。

目前仓库里还没有现成的芯片适配。我们用模拟耳机和真实手机做过测试，**还没有在真实的耳机芯片上运行过**，量产前请先按[实测步骤](docs/m0/README.md)在自己的芯片上验证。如果你在做某款芯片的适配，欢迎[提 Issue](https://github.com/NiceMatrix-Technologies/ohacp/issues/new/choose) 告诉我们。

## 配套 App 和量产合作

配套的手机 App 我们已经开发完成。耳机厂家和方案商如果有兴趣，可以联系我们，我们会配合你完成联调。联调完成后，耳机可以直接出货，不用自己再开发 App。

公司网站：[www.nicematrix.ca](https://www.nicematrix.ca)，合作意向可以直接填写[联系表单](https://www.nicematrix.ca/contact-us/)。

## 常见问题

### 我现在的蓝牙耳机能用吗？

要看厂家有没有在固件里加入 OHACP。买来的耳机没法自己安装，如果希望它支持通话录音，可以把这个项目推荐给耳机厂家。

### iPhone 不是已经能通话录音了吗？

iOS 18.1 起，系统自带的电话 App 可以录音，但只在部分地区提供，第三方 App 仍然拿不到通话声音。用耳机录就没有这个限制，录下来的声音也能交给你自己的 App 做转写和翻译。

### 微信电话、网络会议能录吗？

只要声音走的是蓝牙通话链路就能录，耳机不区分是普通电话还是微信、QQ 语音。

### 会影响通话质量吗？

SDK 只读取通话声音，不修改，也不会让通话等它。具体到某一款芯片，还需要实际测试。

### 通话录音合法吗？

各地规定不一样，不少地方要求先征得对方同意。做产品时请让用户自己决定要不要录，录音时有明确的提示，并遵守当地法律。

## 文档

| 内容 | 位置 |
|---|---|
| 协议规范（中文、英文）和测试向量 | [`spec/`](spec/README.md) |
| 固件 SDK 接入 | [`firmware/`](firmware/README.md) |
| 音频编解码 | [`codec/`](codec/README.md) |
| 通话降噪和主动降噪 | [`dsp/`](dsp/README.md) |
| 模拟耳机、一致性测试、配置工具 | [`tools/`](tools/README.md) |
| 架构和设计决策 | [`docs/architecture.md`](docs/architecture.md)、[`docs/adr/`](docs/adr/README.md) |

## 参与贡献

欢迎提交代码、芯片适配和实测数据，动手前请先看[贡献指南](CONTRIBUTING.md)。使用中有问题可以到[讨论区](https://github.com/NiceMatrix-Technologies/ohacp/discussions)提问，安全问题请按 [SECURITY.md](SECURITY.md) 私下告诉我们。

## 许可证

代码采用 [Apache License 2.0](LICENSE)，协议规范（`spec/`）采用 [CC BY 4.0](spec/LICENSE)，任何人都可以按规范自己实现。

NiceMatrix 另有 iOS、Android 和 Flutter 的 App SDK，不开源，也不在这个仓库里，需要时请联系 [NiceMatrix Technologies](https://www.nicematrix.ca)。
