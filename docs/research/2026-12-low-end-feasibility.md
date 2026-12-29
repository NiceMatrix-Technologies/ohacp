# 中低端耳机可行性调研（2026-12）

> 目的：确定 OHACP 框架在中低端蓝牙耳机上可行的前提，以及哪些问题必须在 M0 用样机实测。
> 标注：**[官方]** 厂商或标准组织资料；**[社区]** 博客 / 论坛，可信度有限；**[计算]** 由公式推出；**[待测]** 必须实测。

## 1. 市场：中低端是主战场

- 2025 年 9 月 TWS 蓝牙主控出货中，杰理约 37%、中科蓝讯约 34%，其后是苹果、恒玄、高通、物奇。[社区，潮电智库统计转载](http://www.shoujibao.cn/news/show-htm-itemid-339623.html)
- 2024 年上半年主流 TWS 芯片数量占比：杰理、中科蓝讯各 29.73%，恒玄 16.22%，达发 13.51%，高通 10.81%。[券商研报](https://pdf.dfcfw.com/pdf/H3_AP202506251697539456_1.pdf)
- 杰理、中科蓝讯的单颗价格约 1 元量级，竞争集中在低价段。[社区](https://www.sohu.com/a/892866017_121960420)
- 中科蓝讯 2025 年 AI 方案按 BT897x / BT891x / AB573x 分别覆盖高 / 中 / 低端。[社区](https://52audio.com/archives/233764.html)

结论：不支持杰理和中科蓝讯的中低端型号，就覆盖不到大多数耳机。物奇、炬芯、博通集成、泰凌微等也应作为后续适配对象。

## 2. 芯片侧：已知事实

### 杰理

- 杰理已有"通话录音"能力：上行麦克风与下行喇叭数据经 BLE 或 SPP 发给 App；BLE / SPP 方式列出的芯片系列为 697N、700N、701N、708N、709N、689N、710N。[社区，转述杰理资料](https://blog.csdn.net/u013820168/article/details/148486534)
- SDK 可在板级配置或可视化工具中打开 OPUS / SPEEX 编码，编码结果可在回调中取得后自行发送。[社区](https://blog.csdn.net/u013820168/article/details/148486534)
- 官方 App SDK 的翻译流程：设备上传 16 kHz 单声道 Opus 实时帧（A2DP / eSCO / 麦克风），App 回传 Opus 译音给设备播放。[官方](https://doc.zh-jieli.com/Apps/iOS/jielihome/zh-cn/master/Development/translation_desc.html)
- 杰理自有 App 协议为 RCSP（私有）。[官方](https://github.com/Jieli-Tech/Android-JL_Bluetooth)

含义：杰理中高端系列很可能可以直接用档位 B（厂商 Opus）；最低端型号是否有余量跑编码、是否开放采集点，**[待测]**。

### 中科蓝讯

- 部分 SDK 需要换用带 BLE 的协议栈库（`libbtstack_dm.a` 同时含 BLE 与 TWS），并在 `config.h` 打开 `LE_EN` 等宏。[社区](https://blog.csdn.net/hwd00001/article/details/131200689)
- 自有 App 协议 AB-Mate；通话中处理 App 消息需要在通话 / 响铃的消息处理函数中单独添加。[社区](https://blog.csdn.net/weixin_45416637/article/details/148516153)
- 社区资料称 SDK 对应用层屏蔽了音频接收与解码。[社区](https://blog.csdn.net/qq_40860986/article/details/104596069)
- GitHub 上的官方 `bluetrum_sdk` 停留在 2022 年，看不出是否覆盖 AB56x / AB57x 耳机。[官方 GitHub](https://github.com/BLUETRUM)

含义：中科蓝讯是否开放通话上下行采集点是**最大的不确定项**，可能需要原厂在库内提供钩子。框架上把采集接口抽象为"平台提供帧回调"，不依赖具体实现。

### 通用

- 支持宽带通话（WBS）的耳机都有 mSBC 编码器（上行）和解码器（下行），两个方向的 mSBC 帧天然存在，透传几乎不增加算力（档位 A）。是否能在库外取到帧，**[待测]**。
- IMA ADPCM 每采样只需几十条整数运算、状态 4 字节，适合作为通用兜底编码。[计算]
- Opus 在小 MCU 上的编码器状态，社区报告从约 16–24 KiB（裁剪后）到约 40 KiB 不等，没有权威实测。[社区](https://lists.xiph.org/pipermail/opus/2021-March/004521.html) 因此 Opus 不能作为低端前提。

## 3. 链路侧

- iOS 的连接参数只能由外设请求，App 无法修改。[官方，Apple DTS 在开发者论坛的回复](https://developer.apple.com/forums/thread/773555)（另见 [770717](https://developer.apple.com/forums/thread/770717)）
- iOS 常见最小连接间隔 15 ms，每事件约 4–5 包；有开发者在 iOS 18 上测得 2M PHY + DLE 下约 560–600 kbps。[社区](https://developer.apple.com/forums/thread/845711)
- 没有找到"通话（eSCO）进行中 BLE 持续吞吐"的公开实测；eSCO 每个间隔都要求固定收发时隙，BLE 只能见缝插针。[专利文本](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/9100108)（另见 [12289608](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/12289608)）
- [计算] 15 ms 间隔、每事件 4 包：MTU 23 时 ≈ 42 kbps；因此 MTU 23 设备只能稳定承载 32 kbps 档位。

## 3a. 存储侧（2026-12-09 补充）

- [计算] 每分钟数据量：mSBC 双轨约 0.9 MB，Opus 16 kbps 双轨约 240 KB，ADPCM 8 kHz 混音约 252 KB。按常见情况，低端耳机的 Flash 多为 1–2 MB 量级，且大部分被固件、OTA 备份和提示音占用 [待测]，因此低端耳机上的离线存录音不现实，手机是主要存储。
- [计算] RAM 缓冲：16 KiB 在 33.6 kbps 下约存 4 s，在 mSBC 双轨下约 1 s；足以补传短时拥堵造成的缺失，不足以覆盖断线（BLE 监督超时就要 2–6 s）。
- 很多低端芯片的程序直接从 SPI Flash 运行；擦写 Flash 时，若 SDK 不支持擦除挂起，CPU 可能暂停。SPI NOR 规格书中扇区擦除的典型值为几十毫秒、最大值数百毫秒，通话中写 Flash 可能影响通话 [待测，M0 T5]。对策见 ADR-0008。

## 4. M0 必须实测的项目

完整步骤与合格标准见 [`docs/m0/`](../m0/)。

每个目标芯片（至少：杰理低端 + 中端各一款、中科蓝讯 AB56x/AB57x 一款）：

1. **通话中 BLE 持续吞吐**：iOS 与 Android 各一台，单耳 / TWS，宽带 / 窄带通话，连续 30 分钟，记录 P50 / P95 / 最低值和通话主观质量。
2. **可用资源**：通话 + TWS + BLE 同时工作时的空闲 RAM、栈高水位、剩余 Flash（含 OTA 备份）。
3. **采集点**：上行（AEC/ENC 后、编码前）PCM 或 mSBC 帧、下行（解码 / PLC 后）PCM 或 mSBC 帧，是否能在库外获取；是否需要原厂提供钩子。
4. **编码器**：厂商已有编码器（Opus / Speex / mSBC / ADPCM）在通话中能否并行运行，增加的 CPU 占用。
5. **TWS 行为**：BLE 连在哪只耳机、主副耳切换时 BLE 是否断开、采集在哪只耳机进行。
6. **BLE 参数**：最大 MTU、是否支持 DLE / 2M PHY、连接参数更新是否被手机接受。

## 5. 授权与编解码器风险

- LC3：Fraunhofer 说明 LC3 用于 Bluetooth SIG 音频 Profile 之内；在自定义 GATT 中传输并由 App 解码是否需要额外专利授权没有确认，因此协议 1.0 不使用 LC3。liblc3 代码本身为 Apache-2.0。[官方](https://www.iis.fraunhofer.de/en/ff/amm/lizenz/patent.html) [Debian 版权信息](https://metadata.ftp-master.debian.org/changelogs/main/libl/liblc3/stable_copyright)
- Opus：RFC 6716 开放标准，参考实现为 BSD 风格许可，并公布了专利授权声明。[IETF](https://www.rfc-editor.org/rfc/rfc6716)
- SBC / mSBC 解码（手机端）：BlueZ 的 SBC 库为 LGPL；Google 的 libsbc 在镜像中标注 Apache-2.0，引入前需核对原仓库许可证。[google/libsbc](https://github.com/google/libsbc)
