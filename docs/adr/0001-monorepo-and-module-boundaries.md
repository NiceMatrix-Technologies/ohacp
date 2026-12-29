# ADR-0001 单仓库与模块边界

**状态**：已接受，已实现；"一个仓库"已被 [ADR-0016](0016-app-sdk-closed-source.md) 替代

## 背景
OHACP 包含协议规范、耳机固件 SDK、手机端引擎、三种语言的 App SDK、工具和测试。协议改动通常同时影响固件和 App；方案商集成时希望"拷一个目录就能编译"。

## 决策
- 一个仓库、一条版本线、一份 changelog。
- 顶层目录：`spec/ proto/ codec/ firmware/ dsp/ tools/ tests/ docs/ changelog/`。`codec/`（2026-12-09 增加）放固件与手机共用的可移植编解码，避免手机端依赖固件目录。
- 固件相关代码全部在 `firmware/` 下；厂商 API 只允许出现在 `firmware/platform/<vendor>/`。
- 依赖只能自上而下（见 `docs/architecture.md` 第 3 节）。
- 模块单测放在模块自己的 `tests/` 子目录，跨模块测试放顶层 `tests/`。
- 将来如需按目录采用不同许可证，目录边界已经可以直接对应，不需要搬代码。

## 理由
协议、固件、App 在同一次提交中保持一致；一致性测试可以覆盖整条链路；方案商只需关心 `proto/` 和 `firmware/`。

## 后果
协议改动要同时更新固件、工具和测试。
