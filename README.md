<div align="center">

# Open Hearable Audio Capture Platform（OHACP）

**开放耳机音频采集平台：让每一副蓝牙耳机，包括低成本 TWS，都能做通话录音、实时转写和翻译。**

开放协议 · 可移植 C99 固件 SDK · 零 BOM 增量 · 协议与固件开源

[English](README.en.md) · [架构](docs/architecture.md) · [调研](docs/research/2026-12-low-end-feasibility.md) · [参与贡献](CONTRIBUTING.md)

</div>

> **项目状态：早期开发。** 框架与协议正在评审，暂无可量产代码。本页所有资源数字都是设计目标或计算值，实测结果会注明芯片和固件版本后再公布。欢迎方案商和开发者现在就参与讨论和芯片适配。

---

## 为什么需要 OHACP

- **手机录不了通话。** iOS 不向第三方 App 开放通话音频，新版 Android 也基本封死。但耳机本来就在通话链路里，上行（你说的话）和下行（对方说的话）都会经过耳机。
- **每家都是私有协议。** 杰理有 RCSP，中科蓝讯有 AB-Mate，高端品牌各有一套。App 只能逐家适配，方案商也要为每个 App 重复开发。
- **低端耳机被排除在外。** 现有的"AI 耳机"方案大多依赖高端芯片的算力和存储，而出货量最大的是中低端耳机。

OHACP 用**一套开放协议 + 一份可移植 SDK** 解决这件事：耳机按 OHACP 实现一次，就能被所有支持 OHACP 的 App 使用。

## 对方案商和品牌：你能得到什么

| | |
|---|---|
| **新卖点，零 BOM** | 纯固件升级，为现有方案增加通话录音、转写、AI 纪要、翻译能力 |
| **低端也能用** | 优先复用芯片已有的 mSBC / CVSD 编码帧，或用极低算力的 ADPCM；只需几 KiB RAM 缓冲（设计目标） |
| **不碰通话质量** | 只读旁路，缓冲满了只丢录音并如实报告，绝不阻塞通话；所有功能可编译期关闭 |
| **接入现成 App** | 计划首批接入 NiceNote（乐趣记事本）与 NiceRecorder（易录音）：接入后，你的耳机可以直接用上它们的录音、转写和翻译 |
| **一次适配，多处复用** | 协议开放，任何 App 都可以实现；不需要为每个 App 单独开发 |
| **固件商用免费** | 耳机侧代码采用 Apache-2.0：可闭源集成进量产固件，不收授权费，不要求公开你的代码 |
| **集成简单** | 拷贝源码目录 + 一个配置头文件 + 实现一组小的平台接口，不需要改蓝牙协议栈 |

## 工作原理

```text
 手机 ── HFP / LE Audio 通话（原样保留）──▶ 耳机
                                              │ 只读旁路：上行 + 下行
                                              ▼
                                     OHACP 固件 SDK（C99）
                                              │ BLE GATT（可选 L2CAP CoC）
                                              ▼
 App ◀── 重组、缺口检测、持久化确认、解码（按规范实现，或使用 NiceMatrix 的 App SDK）
```

- 通话、音乐、TWS 和配对全部走系统标准链路，OHACP 不替换任何东西。
- 音频和控制走一个自定义 BLE 服务（3 个特征），iOS 不需要 MFi。
- 时间线区分"有音频 / 真实静音 / 缺失"，缺失一定会被报告，不会被伪装成静音。

## 能力分级（编译估算，待芯片实测）

| 档位 | 面向 | OHACP 代码 | OHACP RAM | 能力 |
|---|---|---|---|---|
| **Nano** | 低端 TWS | 约 17–18.5 KiB | 约 4.5 KiB（含音频队列） | 实时双轨或混音录音，复用原生帧或 ADPCM；绑定、加密、缺口如实报告 |
| **Lite** | 中低端 | 约 30 KiB | 约 16 KiB | + RAM 保留缓冲（断线、停顿后补传）、录音中降档、时间锚点 |
| **Standard** | 中端 | 约 42 KiB | 约 40 KiB | + 离线录音（存 Flash）、自动通话录音 |
| **Pro** | 高端 | 按需 | 按需 | + 降噪、主动降噪、译音回放（规划中） |

数字是 `tools/ohacp-configure/presets/` 里四组示例芯片资源在 Cortex-M0+ / Cortex-M4 / RV32IMC 上的编译链接估算（`-Os`），不是芯片实测。方案商不用按档位套：用 [`tools/ohacp-configure`](tools/ohacp-configure/README.md) 填入芯片还剩多少空间，工具选出放得下的功能，空间多就多选高级功能（[ADR-0012](docs/adr/0012-integration-options.md)）。

协议按独立能力位协商，档位只是典型组合。设备按**实测**结果声明能力，通话中链路拥堵时自动降级，不会阻塞通话。

## 芯片支持

| 厂商 | 系列 | 状态 |
|---|---|---|
| 杰理 JieLi | AC69 / AC70 / JL70 等 | 🔍 调研中（M0） |
| 中科蓝讯 Bluetrum | AB56 / AB57 / BT89 等 | 🔍 调研中（M0） |
| 乐鑫 Espressif | ESP32（双模） | 📋 计划：开源参考硬件 |
| 达发 Airoha · 恒玄 BES · 高通 Qualcomm | — | 📋 计划 |
| 炬芯 · 物奇 · 博通集成 · 泰凌微 · 其他 | — | 🙋 欢迎认领 |

想让你的芯片或方案进入这张表？请[提交芯片适配 Issue](https://github.com/NiceMatrix-Technologies/ohacp/issues/new/choose)。

## 仓库结构

```text
spec/        协议规范、注册表、黄金测试向量
proto/       C99 线格式库（耳机与手机共用）
codec/       可移植编解码，如 IMA ADPCM（耳机编码、手机解码）
firmware/    耳机固件 SDK：core / storage / security / platform/<厂商>
dsp/         OpenANC 等音频算法（与录音协议解耦）
tools/       模拟耳机、命令行、一致性测试、版本工具
tests/       构建验证与测试工具
docs/        架构、ADR、调研、设计
```

## 开发者快速开始

```bash
git clone https://github.com/NiceMatrix-Technologies/ohacp.git
cd ohacp
tools/version/install_hooks.sh          # 启用版本钩子（每个克隆一次）
cmake -S . -B build -G Ninja && cmake --build build && ctest --test-dir build
```

需要 CMake ≥ 3.20 和一个 C99 编译器（clang 或 gcc）。

## 路线图

已完成的部分都只在电脑模拟耳机和手机上验证过，还没有在真实耳机芯片上运行。

- [x] **P0** 仓库框架、版本流程、架构与 ADR
- [x] **P1** 协议规范 1.0 草案（承载、分帧、能力协商、会话、同步、鉴权、录音存储）+ 测试向量；M0 实测后冻结
- [x] **P2** `proto/` 线格式库，含模糊测试
- [x] **P3** 固件核心：实时录音、RAM / Flash 补传、离线录音、自动通话录音、最低档（Nano）；电脑模拟耳机端到端跑通
- **P4** App SDK：不开源，不在本仓库
- [x] **P5** 集成选配：方案商按芯片资源选配功能（`tools/ohacp-configure`），资源多就多选高级功能；降噪、主动降噪随 P6 加入
- [x] **P6** 降噪：降噪模块、协议（切换芯片的主动降噪 / 通透、通话上行降噪）、没有 ANC 硬件的芯片用的 OpenANC 引擎；声学实测待做；调试工具 [OpenANC Designer](tools/openanc-designer/README.md)（桌面 App、命令行、调试通道）已能走完测量、设计、验证和导出，只在模拟耳机上测过
- [x] **通话录音提示**（[ADR-0015](docs/adr/0015-call-recording-notice.md)）：开关和提示音频存在耳机上，录音优先、结果如实上报
- [x] **左右耳切换**（[ADR-0017](docs/adr/0017-tws-role-switch.md)）：通话中换到另一只耳机时接着录同一条；绑定和设置两边一致；一对模拟耳机上验证，真耳机待测
- [x] **对方号码**（[ADR-0018](docs/adr/0018-call-number.md)）：耳机能拿到通话对方的号码时，随录音加密交给 App；真耳机待测
- [x] **耳机设置、状态和动作**（[ADR-0019](docs/adr/0019-device-settings.md)）：均衡器、按键、佩戴检测等设置，两只耳机和充电盒的电量，查找耳机，恢复出厂；任何支持本协议的 App 都能管理耳机；真耳机待测
- [x] **协议一致性测试**（[`tools/conformance`](tools/conformance/README.md)）：照规范单独实现的测试程序，检查任何一只耳机是否符合协议；模拟耳机的各种配置都通过，真耳机待测
- [ ] **M0** 芯片实测：通话中 BLE 吞吐、可用资源、采集点、通话中写 Flash，见 [`docs/m0/`](docs/m0/)（等待开发板）
- [ ] **固件升级**：先在一款开发板上做通，再写进规范（依赖 M0）
- [ ] **P7** ESP32 参考硬件、杰理与中科蓝讯适配（依赖 M0）
- [ ] **P8** 实时翻译：文本 → 译音回放 → 上行注入

## 参与贡献

我们特别需要：

- **方案商 / 固件工程师**：提供芯片在通话中的 BLE 吞吐、空闲 RAM 等实测数据，认领芯片适配。
- **音频 / 算法工程师**：低算力编码、ANC。
- **所有人**：评审协议草案，报告问题。

请先阅读 [CONTRIBUTING.md](CONTRIBUTING.md)。安全问题请按 [SECURITY.md](SECURITY.md) 私下报告。

## 隐私与合规

录音必须由用户明确授权，并有清晰的状态提示；默认不上传云端；通话录音须遵守当地法律及通话参与者同意要求。本项目的兼容性测试不能替代 Bluetooth SIG 资格认证。

## 许可证

- **耳机侧代码**（`proto/`、`codec/`、`firmware/`、`dsp/` 和方案商工具）：[Apache License 2.0](LICENSE)。可免费用于商业产品，可闭源静态链接进量产固件，无需付费或公开你的固件源码；包含贡献者专利授权。
- **协议规范**（`spec/`）：[CC BY 4.0](spec/LICENSE)。任何人都可以按规范独立实现；NiceMatrix 将发布免版税专利不主张承诺（[草案](docs/legal/patent-commitment.md)，法律审查后生效）。
- **App SDK**（iOS / Android / Flutter）：不开源，不在本仓库，使用需与 NiceMatrix 另行约定（[ADR-0016](docs/adr/0016-app-sdk-closed-source.md)）。第三方 App 可以按公开规范自行实现协议。
- **名称与兼容标识**：见[商标政策草案](docs/legal/trademark-policy.md)。

详见 [docs/legal/](docs/legal/README.md)。

---

由 [NiceMatrix Technologies](https://github.com/NiceMatrix-Technologies) 发起并维护。
