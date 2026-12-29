# proto — C99 线格式库 / C99 wire-format library

耳机固件与手机端共用的协议实现，对应规范 [`spec/`](../spec/README.md)。
Shared by the earphone firmware and phone implementations; implements [`spec/`](../spec/README.md).

| 头文件 / Header | 内容 / Content | 规范 / Spec |
|---|---|---|
| `ohacp_registry.h` | 全部编号常量（由 `tools/codegen/gen_registry.py` 从 `spec/registry/registry.json` 生成，勿手改）/ all registry constants (generated, do not edit) | 7 |
| `ohacp_wire.h` | 带边界检查的小端读写 / bounded little-endian reader and writer | 1.4 |
| `ohacp_link.h` | 链路包分片与重组（调用者提供缓冲）/ link packet fragmentation and reassembly (caller-provided buffers) | 2.4 |
| `ohacp_tlv.h` | TLV 解析、关键 TLV 检查、写入 / TLV parsing, critical-TLV check, writing | 3.2 |
| `ohacp_control.h` | 请求、响应、事件消息头 / request, response and event headers | 3.1 |
| `ohacp_audio.h` | 实时与补传音频消息、帧遍历、帧序号还原 / live and catch-up audio messages, frame iteration, sequence restoration | 4.5–4.7, 5.6 |
| `ohacp_crypto.h` | AES-128、AES-CMAC；定义 `OHACP_AES_EXTERNAL` 可换成芯片 AES 硬件 / AES-128 and AES-CMAC; `OHACP_AES_EXTERNAL` selects hardware AES | 6.1 |
| `ohacp_auth.h` | 鉴权 MAC 与会话密钥、请求认证与防重放、音频帧加密 / authentication MACs and session key, request tags and replay counter, audio frame encryption | 6.4–6.6 |

## 约束 / Constraints

C99；无动态分配、无全局可变状态、无浮点；只依赖 `<stdint.h> <stddef.h> <string.h>`；所有输入先校验长度再解析。
C99; no dynamic allocation, no mutable global state, no floating point; depends only on `<stdint.h> <stddef.h> <string.h>`; every input is length-checked before parsing.

## 代码尺寸 / Code size

`tools/size/size_report.sh` 以 `-Os` 编译全部 `proto/src`（含 AES）。以下为**指令集编译值，不是芯片实测**（2026-12-09，OHACP v1.0.3）：
`tools/size/size_report.sh` compiles all of `proto/src` (AES included) with `-Os`. **Instruction-set compile values, not chip measurements** (2026-12-09, OHACP v1.0.3):

| 目标 / Target | 编译器 / Compiler | text | data + bss |
|---|---|---|---|
| Cortex-M0+ (Thumb) | arm-none-eabi-gcc 15.2.1 | 3506 B | 0 |
| Cortex-M4 (Thumb-2) | arm-none-eabi-gcc 15.2.1 | 3536 B | 0 |
| RV32IMC | riscv-none-elf-gcc 15.2.0 | 4794 B | 0 |

RAM 由调用者决定：重组缓冲（例如设备端 2 × 64 B）、AES 扩展密钥 176 B，以及调用栈。
RAM is chosen by the caller: reassembly buffers (e.g. 2 × 64 B on the device), the 176-byte expanded AES key, and stack.

## 测试 / Tests

- `tests/`：单元测试与规范测试向量逐字节复现；`tools/ci/check_vector_sync.py` 保证规范中的每个向量都被测试覆盖。
  Unit tests and byte-exact reproduction of the spec vectors; `tools/ci/check_vector_sync.py` ensures every spec vector is covered.
- `fuzz/`：解析器模糊测试。`-DOHACP_FUZZ=ON`（clang + libFuzzer）为真正的模糊测试；默认构建中以确定性随机输入运行（CTest）。
  Parser fuzz targets: real libFuzzer with `-DOHACP_FUZZ=ON` (clang); deterministic random inputs in the default build (CTest).
