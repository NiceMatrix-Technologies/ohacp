# ohacp-periph — 耳机模拟器 / earphone emulator

在 Mac 上扮演一只 OHACP 耳机：用 CoreBluetooth 外设模式提供 OHACP GATT 服务（`Info` / `RX` / `TX`），运行真实的耳机核心（`firmware/`），合成通话音频，在控制台里模拟通话和佩戴者的按键。用于在没有开发板时开发和测试 App SDK（ADR-0009 第 6 节第 1 步，后台测试 B1–B5）。

Plays an OHACP earphone on a Mac: a CoreBluetooth peripheral serving the OHACP GATT service around the real device core, with synthetic call audio and a console for call events and the wearer's button. For App SDK work before development boards are available.

> **不能用来测吞吐。** Mac 的蓝牙不承担通话，连接参数也和耳机不同；这里测出的速率和延迟不能当作耳机实测（耳机实测见 `docs/m0/` T1）。
> **Not for throughput numbers.** The Mac carries no call and negotiates different link parameters.

## 构建与运行 / Build and run

```
cmake -S . -B build && cmake --build build --target ohacp-periph
build/tools/ohacp-periph/ohacp-periph            # 在"终端"里运行 / run it in Terminal
```

- 第一次运行时 macOS 会请求蓝牙权限，权限记在启动它的程序上（通常是"终端"）。
  The Bluetooth permission prompt is attributed to the launching app (usually Terminal).
- 选项 / options：`--state FILE`（绑定与设备标识，默认 `~/.ohacp-periph/state.bin`）、`--spool-kib N`（RAM 保留缓冲，0 = 只有 `LIVE`，默认 16）、`--flash-kib N`（模拟 Flash，用于离线录音 `ARCHIVE`，镜像文件为状态文件名加 `.flash`，重启模拟器后录音还在；默认 0 = 没有，最大 65536）、`--call-kbps N`（声明的 `LINK_BUDGET`，默认 0 = 未测，App 只用最低档。只用来测降档：Mac 链路的实际吞吐量远低于这个声明值，300 时 App 从 ADPCM 16 kHz 双轨起步，随即降档并出现溢出缺口）、`--name NAME`、`--tws`（左右两只耳机，右耳的状态存在状态文件名加 `.right`）、`--open`（不要求链路加密，仅调试用；规范要求加密）。

## 控制台 / Console

| 命令 | 作用 |
|---|---|
| `accept` / `reject` | 确认或拒绝绑定（相当于耳机按键） |
| `call in` / `call out`，`answer`，`hold` / `resume`，`hangup` | 来电、去电、接通、保持、挂断（发 `CALL_STATE`） |
| `route ear` / `route phone` | 通话声音切到耳机 / 手机 |
| `codec msbc` / `codec cvsd` | 通话编码 |
| `stall <ms>` | 模拟 BLE 停顿：这段时间内不发通知 |
| `status` | 连接、通话、录音、流量 |
| `anc off` / `anc on` / `anc transp` | 在耳机上切换听音模式（相当于耳机按键，发 `NOISE_STATE`） |
| `switch [毫秒]` | （`--tws`）主副耳切换，通话声音中断这么久，默认 150 |
| `lose [毫秒]` | （`--tws`）主耳突然断电，另一只过这么久接到通话，默认 3000 |
| `return` | （`--tws`）断电的那只重新开机，成为副耳 |
| `reset` | 恢复出厂：删除所有绑定、自动录音策略和降噪设置 |

## 模拟的耳机 / What it emulates

- 型号 `OHACP-EMU`，单耳，或 `--tws` 时一对（两个真实的耳机核心，各有自己的时钟，之间是有延迟的模拟链路）。切换时蓝牙服务撤下再重新出现：macOS 不能主动断开手机的连接，所以手机看到的是"服务变化"，不是断线；
- 能力：上行、下行、双轨、混音、时间锚点、降噪控制（主动降噪 3 档、通透 2 档，只在控制台显示；设置不写入状态文件），`SPOOL`（RAM，`SPOOL_VOLATILE`，`--spool-kib 0` 时没有），`OFFLINE`（`--flash-kib` 大于 0 且有保留缓冲时），`AUTO_CAPTURE`（有保留缓冲时；策略存在状态文件里，`status` 显示，`reset` 清除）。模拟 Flash 只能把位从 1 改成 0、按扇区擦除，和真 NOR 一样，但不模拟耗时，不代表芯片实测。
- 通话录音提示（规范 5.11）：能送进上行、App 可写入、最长 8 秒。提示音频和开关只放在内存里，重启模拟器后没有；每次播放结果显示在控制台。提示混进合成的上行音频，所以在上行、双轨和混音录音里都能听到；只录下行的录音不会运行上行通路，耳机报告"上行不可用"，和上行没运行的芯片一样。耳机每条请求最多收 128 字节，写一段 2.5 秒的提示约 110 次请求。
- 编码：IMA ADPCM，8 / 16 kHz，10 / 20 / 40 ms 帧。不模拟原生 mSBC / CVSD 透传。
- 合成音频：上行 440 Hz，下行 660 Hz，混音为两者各半；每秒开头 100 ms 几乎无声，便于在录音里数秒、听出缺口。
- 绑定需要 `accept`（与真实耳机一样需要物理确认，DEV_MODE 关闭）；绑定和设备标识存在状态文件里，重启模拟器后保留。
- 只服务一个手机连接；连接由 `TX` 订阅（或第一次写 `RX`）开始，取消订阅结束。

## 不用蓝牙 / Without Bluetooth

`ohacp-periph-pipe` 是同一个模拟器，通过标准输入输出收发链路包，时间由调用方控制，所有平台都能编译。[一致性测试](../conformance/README.md)用它。格式见 `pipe/periph_pipe.c` 开头。
The same emulator on standard input and output with simulated time, for the conformance tests.

`ohacp-periph-pipe-anc`（随测试编译）是带 ANC 调试（规范 3.13）的调试固件：主动降噪由真实的 OpenANC 引擎完成，两只麦克风和喇叭之间是 Designer 测试用的合成耳机。多五条命令：`noise <电平>`（周围的噪声，0 为关）、`fit <1–5>`（换一次佩戴）、`speaker <百分比>`（喇叭到内侧麦克风的声音变大，像被手捂住）、`outer <百分比>`（外侧麦克风听到的变小，0 为堵住）、`later <毫秒> <命令>`（过一会儿再执行上面的一条）。[Designer 的测量工具](../openanc-designer/README.md)用它测试。
`ohacp-periph-pipe-anc` (built with the tests) is development firmware with ANC debugging and the real OpenANC engine around a synthetic ear.

## 测试 / Test

可移植部分（`periph.c` 等，不含 BLE）在所有平台编译；与手机端引擎的端到端测试在 App SDK 仓库。macOS 外设部分（`periph_mac.m`）只能用真实手机人工验证，例如用 nRF Connect：能看到服务、读 `Info`、订阅 `TX`。

The portable part builds everywhere and is tested against the real phone engine over an in-memory link; the macOS shell is verified by hand with a phone.
