# codec — 可移植音频编解码 / Portable audio codecs

耳机固件（编码）与手机端（解码）共用的编解码实现。C99，无动态分配、无浮点。
Codec implementations shared by the earphone firmware (encoders) and the phone (decoders). C99, no allocation, no floating point.

| 模块 / Module | 说明 / Notes | 规范 / Spec |
|---|---|---|
| `ohacp_adpcm.h` | IMA ADPCM，OHACP 帧格式（4 字节帧头，每帧独立可解码）；状态 3 字节 / OHACP frame format (4-byte header, every frame decodes alone); 3 bytes of state | 4.3, vector V9 |
| `ohacp_cvsd.h` | CVSD 解码（手机端）：HFP 64 kbit/s 比特流，按蓝牙核心规范的 CVSD 参数重建，32 抽头低通后抽取到 8 kHz；状态约 76 字节，段内跨帧连续 / CVSD decoder (phone side): Core Specification reconstruction, 32-tap low-pass, decimation to 8 kHz; state carries over within a segment | 4.3 |

mSBC 解码在手机端，不进耳机固件。
mSBC is decoded on the phone; it is not part of the earphone firmware.

CVSD 的位序由规范 4.3 定义：最早的位在第一个字节的 bit 0。芯片给出的位序不同时，由平台适配层转换；还没有用真实通话帧核对过。
Spec 4.3 defines the CVSD bit order: the earliest bit is bit 0 of the first byte. A chip with another order converts in its platform adapter; not checked with real call frames yet.

## 资源 / Resources

IMA ADPCM 编码 + 解码，`-Os`，**指令集编译值，不是芯片实测**（2026-12-09，OHACP v1.0.5）：Cortex-M0+ 598 B，RV32IMC 762 B，无全局 RAM。
IMA ADPCM encoder + decoder, `-Os`, **instruction-set compile values, not chip measurements**: Cortex-M0+ 598 B, RV32IMC 762 B, no global RAM.

质量（主机测试，440 Hz + 1210 Hz 双音，16 kHz）：信噪比 32.0 dB。真实语音的识别率需在 M0 用中英文样本测试。
Quality (host test, 440 Hz + 1210 Hz two-tone at 16 kHz): SNR 32.0 dB. Speech recognition accuracy on real Chinese and English speech is to be measured in M0.

CVSD、mSBC 质量（主机测试，单音）：CVSD 700 Hz、8 kHz 输出，信噪比 27.6 dB（测试内按规范公式写的编码器生成比特流）；mSBC 1 kHz、16 kHz，信噪比 66.3 dB（libsbc 编码器生成帧）。都只是合成信号，真实通话帧待 M0。
CVSD and mSBC quality (host tests, single tone): CVSD 700 Hz at 8 kHz, SNR 27.6 dB (bitstream from an encoder written in the test from the specification equations); mSBC 1 kHz at 16 kHz, SNR 66.3 dB (frames from libsbc's encoder). Synthetic signals only; real call frames in M0.
