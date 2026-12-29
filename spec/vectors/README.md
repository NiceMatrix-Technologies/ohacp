# 测试向量 / Test vectors

> OHACP 协议 1.0 · **草案** / OHACP protocol 1.0 · **Draft**. 向量由草案阶段的参考脚本生成，P2 会由 `proto/` 的 C 实现重新生成并逐字节核对；两者不一致时以修正后的规范为准。
> Vectors were produced by a draft-stage reference script; P2 regenerates them from the C implementation in `proto/` and compares byte by byte. If they differ, the corrected specification prevails.

所有实现（固件和手机端）都必须逐字节通过这些向量。十六进制按传输顺序书写，空格分隔字节。
Every implementation (firmware and phone) MUST reproduce these vectors byte for byte. Hex is written in transmission order, bytes separated by spaces.

| 文件 / File | 内容 / Content |
|---|---|
| [01-link-and-control.md](01-link-and-control.md) | 链路包分片、HELLO、TLV 跳过与关键 TLV 拒绝 / Link fragmentation, HELLO, TLV skipping and critical-TLV rejection |
| [02-security-and-audio.md](02-security-and-audio.md) | 鉴权、会话密钥、请求认证、音频加密、实时音频消息、帧序号还原 / Authentication, session key, request authentication, audio encryption, live audio messages, sequence restoration |
| [03-codecs.md](03-codecs.md) | IMA ADPCM 表与帧 / IMA ADPCM tables and frame |
| [04-anc-debug.md](04-anc-debug.md) | 测量扫频、参数块与签名 / Measurement sweep, parameter block and signature |

密码学原语以 RFC 4493 的 AES-CMAC 测试向量校验（例 2：密钥 `2b7e1516…`，消息 `6bc1bee2…`，结果 `070a16b4 6b4d4144 f79bdd9d d04a287c`）。
The cryptographic primitive is checked against RFC 4493 AES-CMAC example 2 (key `2b7e1516…`, message `6bc1bee2…`, result `070a16b4 6b4d4144 f79bdd9d d04a287c`).
