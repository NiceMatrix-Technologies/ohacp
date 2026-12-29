# m0-probe — M0 芯片实测探针 / M0 chip measurement probe

M0 测试（[`docs/m0/`](../../docs/m0/)）用的工具：在真实耳机芯片上测通话中的 BLE 吞吐（T1）和通话中写 Flash 的影响（T5）。和 OHACP 协议无关，用测试专用的 GATT 服务，量产固件里不要带。
Tools for the M0 tests: BLE throughput during calls (T1) and the effect of Flash writes during calls (T5) on real earphone chips. Test-only GATT service, unrelated to OHACP; keep it out of production firmware.

| 部分 | 状态 |
|---|---|
| `fw/`：固件探针模块（可移植 C99），方案商接入原厂 SDK | 可用（主机测试通过，未在芯片上跑过） |
| `analyze/`：按 T1 方法统计手机导出的 CSV | 可用 |
| `stats/`：手机端统计（C），iOS、Android 测试 App 共用，与 `analyze/` 脚本规则相同（ctest 交叉核对） | 可用 |
| 手机测速界面：iOS、Android 测试 App 里的"M0 测速"（App SDK 仓库内） | 已做，编译通过；未在手机上连真实探针测过 |
| `mac/`：`m0-probe-mac`，Mac 上的探针替身，用来试手机界面（Mac 的吞吐不代表耳机） | 可用（macOS） |

## 1. GATT 服务 / GATT service

| 名称 | UUID | 属性 | 内容 |
|---|---|---|---|
| 服务 | `37dea0a0-2c6c-4ff2-9173-48e0abd0ea78` | | |
| DATA | `37dea0a1-2c6c-4ff2-9173-48e0abd0ea78` | Notify | 探针包 |
| CTRL | `37dea0a2-2c6c-4ff2-9173-48e0abd0ea78` | Write（有响应） | 命令 |
| STAT | `37dea0a3-2c6c-4ff2-9173-48e0abd0ea78` | Read | 计数器，48 字节 |

不要求加密（测的是链路本身）。广播里带服务 UUID，手机按它扫描。
No encryption required. Advertise the service UUID.

**探针包 / Packet**（小端）：`seq u32`、`t_us u32`（设备时间低 32 位）、`backlog u32`（定速模式下欠发的字节数），之后填充到包长。包长默认 ATT MTU − 3，最大 244。

**命令 / Commands**（CTRL，小端）：

| 操作码 | 参数 | 说明 |
|---|---|---|
| `01` START | `mode u8`（0 尽力发送，1 定速）、`rate_kbps u16`、`payload u16`（0 = MTU − 3）、`seconds u16`（0 = 直到 STOP） | 开始发送 |
| `02` STOP | | 停止发送 |
| `03` RESET_STATS | | 计数器清零 |
| `10` FLASH_START | `mode u8`（0 边擦边写，1 预先擦除）、`rate_kbps u16` | 开始 Flash 写入测试（T5） |
| `11` FLASH_STOP | | 停止 Flash 测试 |

**STAT**：12 个 `u32`：已发包数、已发字节、栈拒绝次数、最长阻塞（µs，从第一次被拒到下一次成功）、最大欠发字节、当前欠发字节、擦除次数、编程次数、Flash 出错次数、最长擦除（µs）、最长编程（µs）、Flash 最大落后字节。

## 2. 接入原厂 SDK / Integrating into a vendor SDK

1. 把 `fw/m0_probe.c`、`fw/m0_probe_flash.c` 加入工程，头文件目录 `fw/`。
2. 在原厂 SDK 里注册上面的 GATT 服务，实现 `m0_probe_port_t`：
   - `notify`：发一个 DATA 通知，栈忙时返回非 0（**不要等待**）；
   - `now_us`：微秒时钟；
   - 做 T5 时：`flash_erase`、`flash_prog`（测试专用的 Flash 区域，不能和程序、OTA、提示音区重叠）、`flash_sectors`、`flash_sector_size`、`flash_page`；
   - 可选 `gpio_mark`：Flash 操作期间拉高一个 GPIO，接逻辑分析仪。
3. 连接、MTU 变化、断开时调用 `m0_probe_connected()`、`m0_probe_mtu_changed()`、`m0_probe_disconnected()`；CTRL 写入时调用 `m0_probe_ctrl()`；STAT 读取时返回 `m0_probe_stats()`。
4. 在 BLE 发送完成事件里、以及一个 1–10 ms 的定时器里调用 `m0_probe_poll()`。它在优先级低于通话音频的任务里运行。

T5 预先擦除模式：`FLASH_START` 后先逐个扇区擦除整个区域（每次 `poll` 一个扇区），**请在通话开始前发送**；写满一轮后改为边擦边写。64 kbit/s 每分钟需要 480 KiB。

## 3. 手机端记录与统计 / Recording and analysis

测试 App 的"M0 测速"订阅 DATA，每收到一包记一行 CSV；开头几行 `#` 记下手机型号和系统、耳机名、MTU / PHY、测试项、设置和备注（统计脚本跳过这些行）：

```
rx_ms,seq,dev_us,len,backlog,event
0,,,,,connect
12.5,0,1250000,244,0,
...
```

- `rx_ms`：手机单调时钟毫秒；`seq`、`dev_us`、`backlog` 来自包头；`len` 为包长；
- 连接、断开写一行事件（`event` = `connect` / `disconnect`）。

统计：

```
tools/m0-probe/analyze/m0_probe_analyze.py run.csv                # 尽力发送：吞吐上限
tools/m0-probe/analyze/m0_probe_analyze.py run.csv --rate 64     # 定速：按 T1 判定是否合格
```

输出每秒吞吐的第 5 / 50 百分位和最小值（第 5 百分位即 `call_kbps` 的候选值，所有参考手机取最小）、丢包、乱序、最长停顿、欠发增长、断线次数。`--rate` 时按 T1 判定：不丢包、不断线、欠发不持续增长、中位数不低于设定速率。通话质量仍按 `docs/m0/procedures.md` 的盲听方法单独评估。

手机 App 还没做好时，可以用 Android 的蓝牙 HCI 日志或 Mac 的 PacketLogger 抓包，按上面的格式导出 CSV 再统计。

## 4. 测试 / Tests

`ctest -R m0_probe`：主机上用模拟的 BLE 栈（每毫秒能接受的通知数）和 RAM Flash 测试定速、尽力发送、栈停顿、命令校验、两种 Flash 模式（不会编程未擦除的字节）；统计脚本自检。
