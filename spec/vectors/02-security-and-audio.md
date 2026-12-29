# 向量 02：安全与音频 / Vectors 02: security and audio

## V4 鉴权 / Authentication

| 输入 / Input | 值 / Value |
|---|---|
| 绑定密钥 / Binding key K | `00 01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0f` |
| device_id | `a1 a2 a3 a4 a5 a6 a7 a8` |
| binding_id | `01` |
| nonce_c | `c0 c1 c2 c3 c4 c5 c6 c7` |
| nonce_d | `d0 d1 d2 d3 d4 d5 d6 d7` |

| 输出 / Output | 值 / Value |
|---|---|
| ctx（25 B） | `01 c0 c1 c2 c3 c4 c5 c6 c7 d0 d1 d2 d3 d4 d5 d6 d7 a1 a2 a3 a4 a5 a6 a7 a8` |
| mac_d = CMAC₈(K, "OHACP-D" ‖ ctx) | `9e 22 63 ca 39 9e 99 1b` |
| mac_c = CMAC₈(K, "OHACP-C" ‖ ctx) | `2a 34 77 cd 0b dd b9 1d` |
| SK = CMAC(K, "OHACP-S" ‖ ctx) | `25 dc 85 2d b2 fe fc 9e 8a 22 64 44 68 45 12 c7` |

| 消息 / Message | 十六进制 / Hex |
|---|---|
| AUTH_CHALLENGE（seq 0x0100） | `11 00 00 01 01 c0 c1 c2 c3 c4 c5 c6 c7` |
| 响应 / Response | `11 00 00 01 00 d0 d1 d2 d3 d4 d5 d6 d7 9e 22 63 ca 39 9e 99 1b` |
| AUTH_PROVE（seq 0x0101） | `12 00 01 01 01 2a 34 77 cd 0b dd b9 1d` |
| 响应 / Response（session 1，permissions 0x07） | `12 00 01 01 00 01 07` |

## V5 请求认证 / Request authentication（V4 的 / SK from V4，session 1）

| 消息 / Message | 十六进制，末 4 字节为 tag / Hex, last 4 bytes = tag |
|---|---|
| STOP_RECORDING，counter 1，recording_id 7 | `21 01 01 00 07 00 00 00 38 68 6c d3` |
| ACK_COMMIT，counter 2，recording 7，音轨 / track 0 next_seq 500，音轨 / track 1 next_seq 498 | `30 01 02 00 07 00 00 00 02 00 f4 01 00 00 01 f2 01 00 00 af db 9e bd` |

tag = CMAC(SK, "OHACP-R" ‖ counter(u32 小端 / LE) ‖ tag 之前的消息字节 / message bytes before tag) 的前 4 字节 / first 4 bytes。

## V6 实时音频：2 个 mSBC 帧（加密） / Live audio: 2 encrypted mSBC frames

recording_id 7，音轨 / track 1，首帧完整序号 / first full sequence number 0x00010005（seq16 = 0x0005），SK 取自 / from V4。帧明文为测试数据（以 0xAD 开头，不是真实 mSBC 码流）/ Frame plaintext is test data (starts with 0xAD, not a real mSBC stream).

| 项 / Item | 十六进制 / Hex |
|---|---|
| 帧 1 计数块 0 / Frame 1 counter block 0 | `07 00 00 00 01 01 05 00 01 00 00 00 00 00 00 00` |
| 帧 1 明文 / Frame 1 plaintext | `ad 00 03 06 09 0c 0f 12 15 18 1b 1e 21 24 27 2a 2d 30 33 36 39 3c 3f 42 45 48 4b 4e 51 54 57 5a 5d 60 63 66 69 6c 6f 72 75 78 7b 7e 81 84 87 8a 8d 90 93 96 99 9c 9f a2 a5` |
| 帧 2 明文 / Frame 2 plaintext（0x00010006） | `ad 01 06 0b 10 15 1a 1f 24 29 2e 33 38 3d 42 47 4c 51 56 5b 60 65 6a 6f 74 79 7e 83 88 8d 92 97 9c a1 a6 ab b0 b5 ba bf c4 c9 ce d3 d8 dd e2 e7 ec f1 f6 fb 00 05 0a 0f 14` |
| 消息 / Message（117 B，hdr 0x11 = FRAMES, track 1, 2 frames） | `11 05 00 e7 a7 42 24 12 73 ab d4 ed 04 1f 55 ef 6b 30 ba e7 a5 36 07 d8 b8 53 5b c1 28 c9 79 1c 63 94 54 3d 7e f7 3e 56 00 73 8e 41 02 f6 11 c2 9c dc 78 c7 2e 89 4c e9 e4 54 ba 0c 66 b4 7b 6d 98 e5 fd 9a 0e 62 f7 e7 79 6b 3c 20 62 93 69 6b ae cb ff 91 ca 4f 43 b8 a6 da 38 8f f4 cc 88 65 f9 fc f2 ee bc d6 c9 ba bf 63 d4 32 14 06 4f d3 98 94 3f a0 d2` |
| ATT MTU 247：1 个链路包 / 1 link packet（CH=1，LSEQ=9） | `d9 11 05 00 e7 a7 42 24 12 73 ab d4 ed 04 1f 55 ef 6b 30 ba e7 a5 36 07 d8 b8 53 5b c1 28 c9 79 1c 63 94 54 3d 7e f7 3e 56 00 73 8e 41 02 f6 11 c2 9c dc 78 c7 2e 89 4c e9 e4 54 ba 0c 66 b4 7b 6d 98 e5 fd 9a 0e 62 f7 e7 79 6b 3c 20 62 93 69 6b ae cb ff 91 ca 4f 43 b8 a6 da 38 8f f4 cc 88 65 f9 fc f2 ee bc d6 c9 ba bf 63 d4 32 14 06 4f d3 98 94 3f a0 d2` |

ATT MTU 23：7 个链路包 / 7 link packets（LSEQ 9–15）：

```
99 11 05 00 e7 a7 42 24 12 73 ab d4 ed 04 1f 55 ef 6b 30 ba
1a e7 a5 36 07 d8 b8 53 5b c1 28 c9 79 1c 63 94 54 3d 7e f7
1b 3e 56 00 73 8e 41 02 f6 11 c2 9c dc 78 c7 2e 89 4c e9 e4
1c 54 ba 0c 66 b4 7b 6d 98 e5 fd 9a 0e 62 f7 e7 79 6b 3c 20
1d 62 93 69 6b ae cb ff 91 ca 4f 43 b8 a6 da 38 8f f4 cc 88
1e 65 f9 fc f2 ee bc d6 c9 ba bf 63 d4 32 14 06 4f d3 98 94
5f 3f a0 d2
```

## V7 缺口、静音与元数据 / Gap, silence and metadata

| 消息 / Message | 十六进制 / Hex |
|---|---|
| GAP：track 0，seq16 0x0010，25 frames，reason OVERFLOW | `41 10 00 19 00` |
| SILENCE：track 1，seq16 0x0100，50 frames，静音检测 / silence detection | `90 00 01 32 00` |
| POSITION：track 0，recording 7，segment 2，seq 0x00012345 | `c0 45 23 07 00 00 00 02 00 45 23 01 00` |
| TIME_ANCHOR：track 1，seq16 0x2345，anchor 123456789012 µs | `d1 45 23 14 1a 99 be 1c 00 00 00` |

## V8 帧序号还原 / Frame sequence number restoration

完整序号 / full = next + ((seq16 − next) mod 2^16)

| next | seq16 | 结果 / Result |
|---|---|---|
| `0x00000000` | `0x0000` | `0x00000000` |
| `0x0000fff0` | `0x0003` | `0x00010003` |
| `0x0001fffe` | `0x0001` | `0x00020001` |
| `0x00000064` | `0x9ca4` | `0x00009ca4` |

## V10 对方号码 / Number of the other party（SK 取自 / from V4，session 1）

recording_id 7，来电 / incoming，号码 / number `+17805550123*45#678`（虚构 / fictitious，两个分组 / two blocks）

| 项 / Item | 十六进制 / Hex |
|---|---|
| 计数块 0 / Counter block 0 | `07 00 00 00 00 02 00 00 00 00 00 00 00 00 00 00` |
| 密文 / Ciphertext | `c9 2a 48 1a ab 58 ba cd a1 ca 98 83 88 88 22 33 a9 25 9c` |
| CALL_NUMBER 事件 / event | `8c 01 07 00 00 00 01 c9 2a 48 1a ab 58 ba cd a1 ca 98 83 88 88 22 33 a9 25 9c` |
