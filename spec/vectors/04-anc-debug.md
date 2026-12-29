# 向量 04：ANC 调试 / Vectors 04: ANC debugging

规范 3.13。/ Spec 3.13.

## V10 扫频 / Sweeps

`N`：一次扫频的采样数；CRC-32（IEEE 802.3，同 zlib `crc32`）按 s16 小端计算，覆盖一次扫频和之后的静音。
`N`: samples of one sweep; the CRC-32 (IEEE 802.3, as zlib `crc32`) covers one sweep and its pause as little-endian s16.

| 项 / Item | A | B |
|---|---|---|
| 采样率 / Sample rate | 48000 | 16000 |
| `start_hz` | 20 | 100 |
| 终止频率 / End frequency | 20000 | 7000 |
| `duration_ms`、`pause_ms` | 1000、100 | 100、20 |
| `amplitude` | 8000 | 20000 |
| `N` | 48000 | 1600 |
| `growth` | 618095 | 11404468 |
| x[0 … 7] | `[0, 0, 0, 0, 0, 1, 1, 2]` | `[0, 4, 19, 44, 78, 122, 176, 239]` |
| x[N/2 … N/2 + 7]（s16 LE） | `0b e8 77 e6 10 e5 d8 e3 d2 e2 ff e1 60 e1 f7 e0` | `59 4c f6 42 67 32 64 1c 41 03 b3 e9 84 d2 42 c0` |
| x[N − 8 … N − 1] | `[-79, 21, 25, -50, 48, -32, 10, 0]` | `[250, 130, -370, 442, -375, 230, -85, 0]` |
| 采样总数 / Samples in the CRC | 52800 | 1920 |
| CRC-32 | `0xF050E9DE` | `0xFB75E3B7` |

## V11 参数块 / Parameter block

`design` = 7，`listen` = 1，`level` = 2，`out_limit` = 16422，`ff_gain` = 32767，`fb_gain` = 16384，前馈 1 级、反馈 1 级、没有音乐补偿。
One feedforward and one feedback section, no music compensation.

| 项 / Item | 值 / Value |
|---|---|
| K_design | `10 11 12 13 14 15 16 17 18 19 1a 1b 1c 1d 1e 1f` |
| 前馈 / Feedforward `b0, b1, b2, a1, a2` | `[268435456, -134217728, 0, -429496730, 0]` |
| 反馈 / Feedback `b0, b1, b2, a1, a2` | `[53687091, 0, -53687091, -858993459, 429496730]` |
| 内容 / Content（56 B） | `07 00 00 00 01 02 26 40 ff 7f 00 40 01 01 00 00 00 00 00 10 00 00 00 f8 00 00 00 00 66 66 66 e6 00 00 00 00 33 33 33 03 00 00 00 00 cd cc cc fc cd cc cc cc 9a 99 99 19` |
| `mac` | `5d ef 68 7f 07 5f 6f 6b 94 0a 6e 95 b9 d1 70 62` |
