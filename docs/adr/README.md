# 架构决策记录（ADR）

每个影响兼容性、模块边界或长期维护的决策写成一份 ADR：背景、决策、理由、后果。已接受的 ADR 不修改，被替代时新增一份并在旧文件顶部注明"已被 ADR-XXXX 替代"。

| 编号 | 标题 | 状态 |
|---|---|---|
| [0001](0001-monorepo-and-module-boundaries.md) | 单仓库与模块边界 | 已接受，“一个仓库”被 0016 替代 |
| [0002](0002-single-c-protocol-implementation.md) | 线格式只有一份 C99 实现 | 已接受，已实现 |
| [0003](0003-gatt-bearer-three-characteristics.md) | GATT 承载：3 个特征 + 逻辑通道复用 | 已接受，已实现 |
| [0004](0004-low-end-capability-ladder.md) | 中低端优先的能力阶梯与编码选择 | 已接受，已实现 |
| [0005](0005-reliability-and-gap-semantics.md) | 可靠性、持久化确认与缺口语义 | 已接受，已实现 |
| [0006](0006-versioning.md) | 版本：仓库 1.0.0 起，协议 1.0 起 | 已接受，已实现 |
| [0007](0007-licensing.md) | 授权：Apache-2.0 代码 + CC BY 4.0 规范 + DCO | 已接受，代码范围被 0016 替代 |
| [0008](0008-call-safe-storage-and-link-budget.md) | 通话安全的存储写入、实测链路预算与保守起步 | 已接受 |
| [0010](0010-archive-flash-store.md) | 离线录音（`ARCHIVE`）的 Flash 存储 | 已接受 |
| [0011](0011-nano-profile.md) | 最低档（Nano）固件配置 | 已接受，已实现 |
| [0012](0012-integration-options.md) | 集成选配：按芯片资源选功能 | 已接受 |
| [0013](0013-noise-control.md) | 降噪与主动降噪 | 已接受，降噪模块已实现 |
| [0014](0014-openanc-designer-and-debug-channel.md) | OpenANC Designer 与 ANC 调试通道 | 已接受，已实现，声卡录放和安装包待做，待真耳机实测 |
| [0015](0015-call-recording-notice.md) | 通话录音提示 | 已接受，协议与固件已实现 |
| [0016](0016-app-sdk-closed-source.md) | App SDK 不开源，两个仓库 | 已接受 |
| [0017](0017-tws-role-switch.md) | 左右耳切换（TWS） | 已接受，已实现，待真耳机实测 |
| [0018](0018-call-number.md) | 录音附带对方号码 | 已接受，已实现，待真耳机实测 |
| [0019](0019-device-settings.md) | 耳机设置与状态 | 已接受，已实现（固件升级除外），待真耳机实测 |
| [0021](0021-call-app.md) | 语音通话的应用名称 | 未采用，等开发板验证后再定 |
| [0022](0022-anc-debug-wire-format.md) | ANC 调试通道的线格式 | 已接受，已实现，待真耳机实测 |

编号 0009、0020 属于 App SDK，不在本仓库。
