# 向量 01：链路与控制 / Vectors 01: link and control

## V1 HELLO 请求，ATT MTU 23 / HELLO request, ATT MTU 23

链路包最多 20 字节 / link packets of at most 20 bytes.

字段 / Fields：opcode 0x01，session 0，seq 0x1234，min_major 1，max_major 1，max_minor 0，client_rx_max 4096，TLV `CLIENT_NAME` = "NiceRecorder-Example"（20 字节 / bytes），客户端 / client `TAG` = 5。

| 项 / Item | 十六进制 / Hex |
|---|---|
| 消息 / Message（31 B） | `01 00 34 12 01 01 00 00 10 01 14 4e 69 63 65 52 65 63 6f 72 64 65 72 2d 45 78 61 6d 70 6c 65` |
| 链路包 / Link packet 1（S=1 E=0 CH=0 TAG=5） | `85 01 00 34 12 01 01 00 00 10 01 14 4e 69 63 65 52 65 63 6f` |
| 链路包 / Link packet 2（S=0 E=1 CH=0 TAG=5） | `45 72 64 65 72 2d 45 78 61 6d 70 6c 65` |

## V2 HELLO 响应 / HELLO response

字段 / Fields：status OK，major 1，minor 0，dev_rx_max 128，dev_tx_max 244，max_outstanding 1，max_sessions 2，features = CALL_UPLINK | CALL_DOWNLINK | CALL_DUAL | CALL_MIX | TIME_ANCHOR（0x0000010F）。单个链路包 / single link packet，LSEQ = 0。

| 项 / Item | 十六进制 / Hex |
|---|---|
| 消息 / Message（17 B） | `01 00 34 12 00 01 00 80 00 f4 00 01 02 0f 01 00 00` |
| 链路包 / Link packet | `c0 01 00 34 12 00 01 00 80 00 f4 00 01 02 0f 01 00 00` |

## V3 未知 TLV / Unknown TLV

| 情况 / Case | 消息 / Message | 期望 / Expected |
|---|---|---|
| 非关键未知类型 / Non-critical unknown type 0x55 | `01 00 35 12 01 01 00 00 10 55 02 aa bb` | 跳过该 TLV，正常处理 HELLO / Skip the TLV, process HELLO normally |
| 关键未知类型 / Critical unknown type 0x55（类型字节 / type byte 0xD5） | `01 00 36 12 01 01 00 00 10 d5 02 aa bb` | 拒绝整条请求 / Reject the whole request |
| 拒绝响应 / Rejection（status `UNSUPPORTED`，响应体为类型字节 / body = type byte） | `01 00 36 12 12 d5` | |

## V4 降噪控制 / Noise control（3.10）

能力 / Capabilities：主动降噪、通透、上行降噪（`modes` 0x07），3 档主动降噪，2 档通透 / ANC, transparency and uplink noise reduction, 3 ANC levels, 2 transparency levels.

| 项 / Item | 十六进制 / Hex |
|---|---|
| `NOISE_CAP` TLV | `0c 03 07 03 02` |
| `SET_NOISE_CONTROL` 请求体 / request body：主动降噪第 2 档，上行降噪开 / ANC level 2, uplink NR on | `01 02 01` |
| `NOISE_STATE` 消息体 / body：同上，上行降噪被保护规则停掉 / the same, uplink NR stopped by the protection rules | `01 02 01 01` |

| 请求体 / Request body | 能力 / Capabilities | 期望 / Expected |
|---|---|---|
| `02 00 00`（通透 / transparency） | `modes` 0x05（无通透 / no transparency） | `UNSUPPORTED` |
| `01 04 00`（主动降噪第 4 档 / ANC level 4） | 3 档 / 3 levels | `UNSUPPORTED` |
| `00 00 02`（`uplink_nr` = 2） | 0x07 | `INVALID_PARAM` |

## V5 通话录音提示 / Call recording notice（5.11）

能力 / Capabilities：上行、本地、可写入（`flags` 0x07），最长 8000 ms / uplink, local, writable, at most 8000 ms. CRC-32 校验值 / check value：ASCII `123456789` → 0xCBF43926（与 zlib 相同 / as zlib）。

| 项 / Item | 十六进制 / Hex |
|---|---|
| `NOTICE_CAP` TLV | `0d 03 07 40 1f` |
| 提示状态 / Notice state：开，3000 ms，CRC 0xCBF43926，语言 / language `en` | `01 00 b8 0b 26 39 f4 cb 02 65 6e` |
| `WRITE_NOTICE_AUDIO` 第一片 / first chunk：总长 168 字节（2 帧），同一 CRC，`en`，数据 / data `aa bb` | `00 00 00 00 a8 00 00 00 26 39 f4 cb 02 65 6e aa bb` |
| `NOTICE_STATE` 消息体 / body：录音 0x00000102，`PLAYED` | `02 01 00 00 00` |
