# conformance — 协议一致性测试 / device conformance tests

检查一只耳机（或一个模拟的设备）是否符合 [OHACP 协议 1.0](../../spec/zh/01-overview.md)。测试程序扮演手机，只通过协议收发，不看固件内部，所以也能测不是用本仓库代码做的耳机。它是照规范单独写的（Python），不使用 `proto/` 的 C 代码：两份实现互相核对，规范和代码不一致会暴露出来。
Checks whether an earphone (or a simulated device) follows the OHACP protocol 1.0. The test program plays the phone and sees only what goes over the link, so it also tests devices that do not use this repository's code. It is written from the specification, independently of the C code in `proto/`.

## 测真耳机 / A real earphone

需要一台有蓝牙的电脑（macOS、Windows、Linux）和 Python 3.10+。/ A computer with Bluetooth LE and Python 3.10+.

```bash
python3 -m pip install bleak
python3 tools/conformance/ohacp_conformance.py --ble --lang zh --report result.json
```

1. **用测试专用的耳机。** 测试会新建和删除绑定；绑定位用完时，耳机可能会替换掉已有的绑定。测试结束时会删除自己建的绑定。
   Use an earphone reserved for tests: bindings are created and removed, and a full earphone may replace an existing one.
2. 耳机照常和一部手机配对，用来打电话；电脑通过低功耗蓝牙连接同一只耳机。手机上的 OHACP App 先断开。
   The earphone stays paired with a phone for calls; the computer connects over Bluetooth LE. Disconnect OHACP apps on the phone.
3. 按屏幕提示操作：按耳机按键确认绑定、打电话、切换声音、挂断。程序看到事件后自动继续。
   Follow the prompts; the program goes on when it sees the event.

常用选项 / options：`--only 6.4`（只跑一节或一个用例）、`--no-calls`（不打电话）、`--quick`（跳过要等 30 秒的用例）、`--allow-reset`（加测恢复出厂，会清空耳机）、`--address`（指定耳机）、`--configs N`（录多少种音频配置，默认 8）。

> 蓝牙部分目前只用替身程序测过，还没有连过真耳机。
> The Bluetooth part has so far been tested only against a stand-in, not with a real earphone.

## 测模拟的设备 / A simulated device

```bash
cmake -S . -B build && cmake --build build --target ohacp-periph-pipe
python3 tools/conformance/ohacp_conformance.py --pipe "build/tools/ohacp-periph/ohacp-periph-pipe --spool-bytes 65000 --flash-kib 1024 --tws"
```

调试固件（规范 3.13）用 `ohacp-periph-pipe-anc` 代替 `ohacp-periph-pipe`。时间是模拟的，完整跑一遍只要几秒。`--pipe` 后面可以是任何按同样的文本行通信的程序（格式见 [`periph_pipe.c`](../ohacp-periph/pipe/periph_pipe.c) 开头），方案商可以把自己的移植接上来，在电脑上先测。
Time is simulated: a full run takes seconds. Any program that speaks the same lines can take the emulator's place, for example a vendor's own port on a computer.

## 结果 / Results

- 每个用例：`通过`、`失败`（附实际收到的内容）、`跳过`（设备没有声明这项能力，或条件不具备）。跳过不算通过，报告里会写明原因。
- 另有一组规则在整个过程中检查设备发出的每一个包，例如：序号连续、每一帧要么发送要么报告为缺口、音频已加密且能解密成有效的编码帧、帧数和经过的时间相符。
- 返回值：0 = 测到的全部符合；1 = 有不符合；2 = 没能测（没找到耳机等）。`--report` 写出 JSON。

Exit code 0: everything tested conforms; 1: it does not; 2: no test was possible. Skipped cases are listed with the reason and do not count as passed.

## 没有覆盖什么 / What it cannot tell

`--list` 列出全部用例和规则；`--requirements` 列出规范里的每一条"必须 / 不得"以及怎么检查。下面这些从协议上看不出来，要另外测：

- **通话质量和功耗：** 通话中传输、写 Flash 是否影响通话，见 [M0 测试](../../docs/m0/procedures.md)；
- **蓝牙配对的安全级别**（只允许 LE Secure Connections）、两只耳机之间的链路是否加密；
- **音频内容：** 上行、下行是不是对应的人声，只检查格式，不听内容；
- **手机端：** 这里只测耳机，不测 App。

It cannot judge call quality, power, the pairing security level, the link between the earbuds, what the audio sounds like, or clients.

通过这套测试不等于获得认证，见[名称与标识使用政策](../../docs/legal/trademark-policy.md)。/ Passing is not a certification.

## 文件 / Files

| 路径 | 内容 |
|---|---|
| `ohacp_conformance.py` | 命令行 |
| `ohct/crypto.py`、`link.py`、`wire.py`、`messages.py`、`codecs.py` | 协议的独立实现；编号读自 `spec/registry/registry.json` |
| `ohct/client.py`、`stream.py`、`rules.py` | 手机一侧，以及对收到的一切持续检查的规则 |
| `ohct/cases/` | 用例，编号以规范的章节开头 |
| `ohct/transport.py`、`ble.py`、`operate.py` | 模拟设备与蓝牙两种连接；需要人做的操作 |
| `requirements.json` | 规范里每条"必须 / 不得"对应的检查 |
| `tests/` | 测试本工具：规范向量、各种配置的模拟耳机必须通过、`faults.py` 里每一种做错的设备必须被发现 |

加用例时：用 `@case` 写在对应章节的文件里，中文标题加到 `ohct/zh.json`，并在 `tests/faults.py` 加一种会让它失败的设备。自测会检查这三样是否齐全，以及规范的"必须"数量有没有变。
A new case needs a Chinese title in `ohct/zh.json` and a wrong device in `tests/faults.py`; the self-test checks both.
