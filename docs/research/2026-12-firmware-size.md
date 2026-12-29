# 固件代码尺寸分析（v1.0.45）/ Firmware size analysis

> 方法：`tools/size/size_report.sh`，`arm-none-eabi-gcc` 15.2.1，Cortex-M0+，`-Os`，链接时去掉未用代码后 OHACP 在最小镜像中的占用（含用到的 libgcc / newlib 函数）。**全部是编译估算，不是芯片实测。**
> Method: compile-and-link estimates on Cortex-M0+ (-Os); not measured on a chip.

## 1. 现状 / Current numbers

| 配置 | 代码 | RAM（`ohacp_dev_t`） |
|---|---|---|
| 默认（`SPOOL` + `ARCHIVE` + 自动录音） | 35.7 KiB | 25.3 KiB |
| 只有 `LIVE`（`OHACP_CFG_SPOOL_BYTES=0`） | 19.8 KiB | 8.1 KiB |
| 只有 `LIVE` 的小配置（2 KiB 队列、512 B 消息缓冲、1 个会话、2 个绑定位） | 19.6 KiB | 5.6 KiB |

v1.0.45 这一轮去掉了只有 `LIVE` 时用不到的代码：小配置 21.1 → 19.6 KiB（−1.4 KiB），默认配置 −0.5 KiB。做法：只有 `LIVE` 时自动录音策略和保留缓冲的代码在编译期去掉；设备端不再用 64 位除法和有符号除法（各省一段 libgcc 库函数）。

## 2. 小配置的 19.6 KiB 花在哪里 / Where it goes

（按目标文件归类，v1.0.44 的数字，合计约 21.4 KiB，其中约 1 KiB 已在 v1.0.45 去掉）

| 部分 | 约占 | 内容 |
|---|---|---|
| 录音状态与分段 | 5.8 KiB | 开始 / 停止、通话驱动的分段、降档与改配置、控制权、断线重连后的恢复 |
| 安全 | 3.4 KiB | 绑定、鉴权、命令防篡改与防重放、AES-128（软件实现 0.7 KiB）、CMAC |
| 消息编解码 | 3.3 KiB | HELLO、能力、录音、段描述、链路分包、TLV |
| 实时发送 | 3.1 KiB | 打包、加密、POSITION / 缺口、发送队列 |
| 采集与编码 | 1.9 KiB | PCM 输入、IMA ADPCM、编码帧转发 |
| 分发与控制 | 1.7 KiB | 请求分发、状态查询 |
| 库函数 | 约 1 KiB | 除法等（已去掉一部分） |

## 3. 结论 / Conclusion

- 架构文档里 Nano 档"代码 ≤ 6 KiB、RAM ≤ 1 KiB"是写在实现之前的设计目标。按规范 1.0 的必选部分（绑定和鉴权、逐帧加密、分段与缺口语义、断线恢复），**单是安全和消息编解码就已经接近 7 KiB**，6 KiB 做不到。
- 继续用编译开关能再省的（估算，未实现）：
  - 改配置与自动降档（`SET_STREAM_CONFIG`、`BUFFER_STATE` 驱动的降档）做成开关：约 1–1.5 KiB；
  - 只支持一种布局（单轨或混音）、不带时间锚点：约 0.5–1 KiB；
  - 用芯片的硬件 AES（多数蓝牙芯片都有）：约 0.7 KiB；
  - 只在手机端用到的消息解析从设备端剥离：约 0.5 KiB。
  合起来，只有 `LIVE` 的最小配置估计能到 **14–16 KiB 代码**；RAM 去掉音频队列和消息缓冲后约 3 KiB，要到 1 KiB 也需要压缩会话和分包状态。
- 再往下就要改协议本身（例如给最低档定一个更小的必选子集），这属于规范变更。

> 后续：Nano 配置见 [ADR-0011](../adr/0011-nano-profile.md)（v1.0.47：16.9–18.4 KiB、4.4 KiB RAM）。

## 4. 需要决定 / Decision needed

1. Nano 档目标改为"代码 ≤ 16 KiB、RAM ≤ 4 KiB（不含音频缓冲）"，还是保留 6 KiB 并考虑给最低档定协议子集？
2. 第 3 节的几个开关是否继续做？（不改线格式；不支持的请求按规范答 `UNSUPPORTED`。）
3. 真实数字要在杰理、中科蓝讯开发板上用原厂工具链测，以芯片实测为准。
