# spec — OHACP 协议规范 / OHACP Protocol Specification

协议的唯一权威定义。**当前版本：协议 1.0 草案（未冻结，待 M0 实测后冻结）。**
The single authoritative definition of the protocol. **Current version: protocol 1.0 draft (not frozen; to be frozen after M0 measurements).**

规范有中文与英文两个版本，同等有效；两者不一致时视为规范缺陷，以注册表与测试向量为准并修正文本。
The specification exists in Chinese and English, both equally authoritative. Any discrepancy is a specification defect: the registry and the test vectors prevail, and the text is corrected.

| 章节 / Chapter | 中文 | English |
|---|---|---|
| 1 概述 / Overview | [zh/01-overview.md](zh/01-overview.md) | [en/01-overview.md](en/01-overview.md) |
| 2 传输 / Transport | [zh/02-transport.md](zh/02-transport.md) | [en/02-transport.md](en/02-transport.md) |
| 3 控制 / Control | [zh/03-control.md](zh/03-control.md) | [en/03-control.md](en/03-control.md) |
| 4 音频 / Audio | [zh/04-audio.md](zh/04-audio.md) | [en/04-audio.md](en/04-audio.md) |
| 5 录音与同步 / Recording and sync | [zh/05-recording.md](zh/05-recording.md) | [en/05-recording.md](en/05-recording.md) |
| 6 安全 / Security | [zh/06-security.md](zh/06-security.md) | [en/06-security.md](en/06-security.md) |
| 7 注册表 / Registry | [zh/07-registry.md](zh/07-registry.md) | [en/07-registry.md](en/07-registry.md) |
| 测试向量 / Test vectors | [vectors/](vectors/README.md) | [vectors/](vectors/README.md) |

修改规范时必须同时修改两个语言版本。机器可读注册表 [`registry/registry.json`](registry/registry.json) 生成 C 常量（`tools/codegen/`），CI 检查它与两个语言版本的第 7 章一致，并检查每个测试向量都被 C 实现的测试逐字节复现。
Every change must update both language versions. The machine-readable registry [`registry/registry.json`](registry/registry.json) generates the C constants (`tools/codegen/`); CI checks it against chapter 7 in both languages and checks that every test vector is reproduced byte for byte by the C implementation's tests.

线格式、UUID、能力位、存储格式与确认语义是兼容性契约，修改前必须评估兼容性与迁移。
The wire format, UUIDs, capability bits, storage semantics and acknowledgement semantics are compatibility contracts; any change requires a compatibility and migration assessment.

授权 / License：规范文本采用 / specification text under [CC BY 4.0](LICENSE)；实现规范所需的 NiceMatrix 专利见 / NiceMatrix patents needed to implement it: [专利不主张承诺 / patent non-assertion commitment](../docs/legal/patent-commitment.md)（草案 / draft）。

署名 / Attribution：OHACP protocol specification, © 2026 NiceMatrix Technologies Inc. and the OHACP contributors, https://github.com/NiceMatrix-Technologies/ohacp, CC BY 4.0.
