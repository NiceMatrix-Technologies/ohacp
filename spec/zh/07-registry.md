# 7. 注册表

> OHACP 协议 1.0 · 正式版（2026-12-29） · [English](../en/07-registry.md)。已分配的编号只能新增，不能修改或复用。
> 机器可读的版本是 [`registry/registry.json`](../registry/registry.json)，用来生成各语言的常量。

## 7.1 UUID

随机生成的 128 位基址 `1dd2xxxx-b28e-4d94-972b-e9266f2e83ca`，`xxxx` 如下：

| 名称 | UUID |
|---|---|
| OHACP 服务 | `1dd20001-b28e-4d94-972b-e9266f2e83ca` |
| `Info` | `1dd20002-b28e-4d94-972b-e9266f2e83ca` |
| `RX` | `1dd20003-b28e-4d94-972b-e9266f2e83ca` |
| `TX` | `1dd20004-b28e-4d94-972b-e9266f2e83ca` |
| 保留 | `1dd20005` – `1dd200ff` |

## 7.2 逻辑通道

| 值 | 名称 |
|---|---|
| 0 | Control |
| 1 | Live |
| 2 | Bulk |
| 3 | 保留 |

## 7.3 操作码

| 值 | 名称 | 需要会话 | 权限 | 章节 |
|---|---|---|---|---|
| 0x01 | `HELLO` | 否 | — | 3.4 |
| 0x02 | `GET_CAPABILITIES` | 否 | — | 3.5 |
| 0x03 | `GET_STATUS` | 是 | — | 3.6 |
| 0x10 | `BIND_REQUEST` | 否 | — | 6.3 |
| 0x11 | `AUTH_CHALLENGE` | 否 | — | 6.4 |
| 0x12 | `AUTH_PROVE` | 否 | — | 6.4 |
| 0x13 | `UNBIND` | 是 | （他人绑定需 `ADMIN`） | 6.7 |
| 0x14 | `END_SESSION` | 是 | — | 6.7 |
| 0x15 | `GRANT_ACCESS` | 是 | `STORAGE` | 6.9 |
| 0x20 | `START_RECORDING` | 是 | `RECORD` | 5.1 |
| 0x21 | `STOP_RECORDING` | 是 | `RECORD` | 5.2 |
| 0x22 | `SET_STREAM_CONFIG` | 是 | `RECORD` | 5.3 |
| 0x23 | `SET_CAPTURE_POLICY` | 是 | `CONFIGURE` | 5.9 |
| 0x24 | `TIME_SYNC` | 是 | — | 5.9 |
| 0x30 | `ACK_COMMIT` | 是 | `STORAGE` 或控制者 | 5.5 |
| 0x31 | `LIST_RECORDINGS` | 是 | `STORAGE` | 5.6 |
| 0x32 | `GET_RECORDING_INFO` | 是 | `STORAGE` | 5.6 |
| 0x33 | `FETCH` | 是 | `STORAGE` | 5.6 |
| 0x34 | `FETCH_CANCEL` | 是 | `STORAGE` | 5.6 |
| 0x35 | `DELETE_RECORDING` | 是 | `STORAGE` | 5.6 |
| 0x40 | `ACQUIRE_CONTROL` | 是 | `RECORD` | 5.7 |
| 0x41 | `RELEASE_CONTROL` | 是 | — | 5.7 |
| 0x50 | `GET_RECORDING_NOTICE` | 是 | — | 5.11 |
| 0x51 | `SET_RECORDING_NOTICE` | 是 | `CONFIGURE` | 5.11 |
| 0x52 | `WRITE_NOTICE_AUDIO` | 是 | `CONFIGURE` | 5.11 |
| 0x53–0x5F | 保留：译音回放与上行注入 | | | 1.x |
| 0x60 | `GET_NOISE_CONTROL` | 是 | — | 3.10 |
| 0x61 | `SET_NOISE_CONTROL` | 是 | — | 3.10 |
| 0x62 | `ANC_MEASURE` | 是 | `RECORD`、`STORAGE` | 3.13 |
| 0x63 | `ANC_LOAD` | 是 | `CONFIGURE` | 3.13 |
| 0x64–0x6F | 保留：降噪与 ANC 扩展 | | | 1.x |
| 0x70 | `GET_SETTINGS` | 是 | — | 3.11 |
| 0x71 | `SET_SETTING` | 是 | `CONFIGURE` | 3.11 |
| 0x72 | `DEVICE_ACTION` | 是 | `CONFIGURE` / `ADMIN` | 3.12 |
| 0x7F | `VENDOR` | 是 | — | 3.8 |

其余值保留。

## 7.4 事件

| 值 | 名称 | 章节 |
|---|---|---|
| 0x80 | `CALL_STATE` | 5.10 |
| 0x81 | `RECORDING_STATE` | 5.10 |
| 0x82 | `SEGMENT_STARTED` | 4.4 |
| 0x83 | `SEGMENT_ENDED` | 4.4 |
| 0x84 | `BUFFER_STATE` | 5.10 |
| 0x85 | `STORAGE_STATE` | 5.10 |
| 0x86 | `FETCH_DONE` | 5.10 |
| 0x87 | `BIND_RESULT` | 6.3 |
| 0x88 | `CONTROL_CHANGED` | 5.10 |
| 0x89 | `SESSION_ENDED` | 6.7 |
| 0x8A | `NOISE_STATE` | 3.10 |
| 0x8B | `NOTICE_STATE` | 5.11 |
| 0x8C | `CALL_NUMBER` | 5.12 |
| 0x8D | `SETTING_CHANGED` | 3.11 |
| 0x8E | `DEVICE_STATE` | 3.12 |
| 0x8F | `CAPTURE_POLICY` | 5.9 |
| 0xFE | `VENDOR_EVENT` | 3.8 |

## 7.5 TLV 类型

类型号为 7 位（bit 7 为关键标志 `C`，见 3.2）。

| 值 | 名称 | 值格式 | 使用于 |
|---|---|---|---|
| 0x01 | `CLIENT_NAME` | str ≤ 32 | HELLO、BIND_REQUEST |
| 0x02 | `MODEL` | str | GET_CAPABILITIES |
| 0x03 | `FW_VERSION` | str | GET_CAPABILITIES |
| 0x04 | `SDK_VERSION` | u8、u8、u16 | GET_CAPABILITIES |
| 0x05 | `VENDOR_ID` | u16 | GET_CAPABILITIES |
| 0x06 | `CHIP` | str | GET_CAPABILITIES |
| 0x07 | `CODEC_CAP` | 7 字节，可重复 | GET_CAPABILITIES |
| 0x08 | `BUFFER_CAP` | 3 × u32 | GET_CAPABILITIES |
| 0x09 | `BIND_SLOTS` | u8 | GET_CAPABILITIES |
| 0x0A | `TIER` | u8 | GET_CAPABILITIES |
| 0x0B | `LINK_BUDGET` | u16、u16 | GET_CAPABILITIES |
| 0x0C | `NOISE_CAP` | u8、u8、u8 | GET_CAPABILITIES |
| 0x0D | `NOTICE_CAP` | u8、u16 | GET_CAPABILITIES |
| 0x0E | `SETTING_CAP` | u8 和可选范围，可重复 | GET_CAPABILITIES |
| 0x0F | `ACTION_CAP` | u8、u8 | GET_CAPABILITIES |
| 0x10 | `CALL_STATE` | 3 字节 | GET_STATUS |
| 0x11 | `RECORDING_STATE` | 7 字节 | GET_STATUS |
| 0x12 | `BUFFER_STATE` | 6 字节 | GET_STATUS |
| 0x13 | `STORAGE_FREE` | u32 | GET_STATUS |
| 0x14 | `BATTERY` | u8 | GET_STATUS |
| 0x15 | `CONTROLLER` | u8 | GET_STATUS |
| 0x16 | `STORAGE_LOST` | u32 | GET_STATUS |
| 0x17 | `DEVICE_STATE` | 6 字节 | GET_STATUS |
| 0x18 | `CAPTURE_POLICY` | u8、u8 | GET_STATUS |
| 0x19 | `BRAND` | str | GET_CAPABILITIES |
| 0x20 | `ACK_RANGE` | u8、u32、u32，可重复 | ACK_COMMIT |
| 0x21 | `RETAINED` | u8、u32、u32，可重复 | GET_RECORDING_INFO |
| 0x22 | `CALL_NUMBER` | u8、1–24 字节 | GET_RECORDING_INFO |
| 0x7F | 保留（扩展类型） | | |

## 7.6 状态码

| 值 | 名称 | 含义 |
|---|---|---|
| 0x00 | `OK` | 成功 |
| 0x01 | `ACCEPTED` | 已接受，结果以事件异步返回 |
| 0x10 | `UNKNOWN_OPCODE` | 未知操作码 |
| 0x11 | `INVALID_PARAM` | 参数或格式错误 |
| 0x12 | `UNSUPPORTED` | 不支持的功能或关键 TLV（响应体为 TLV 类型字节） |
| 0x13 | `UNSUPPORTED_VERSION` | 无共同的协议主版本 |
| 0x14 | `BAD_STATE` | 当前状态不允许 |
| 0x15 | `BUSY` | 暂时无法处理，稍后重试 |
| 0x16 | `NO_RESOURCES` | 资源不足 |
| 0x17 | `NO_SUPPORTED_CONFIG` | 偏好列表中没有可行配置 |
| 0x20 | `NOT_AUTHENTICATED` | 需要会话 |
| 0x21 | `NOT_PERMITTED` | 会话缺少权限 |
| 0x22 | `AUTH_FAILED` | 鉴权或请求认证失败 |
| 0x23 | `BIND_REJECTED` | 用户拒绝或超时未确认 |
| 0x24 | `NO_BINDING_SLOT` | 绑定位已满 |
| 0x30 | `NOT_FOUND` | 录音不存在（或无权访问） |
| 0x31 | `STORAGE_FULL` | 存储已满 |
| 0x32 | `CAPTURE_UNAVAILABLE` | 当前无法采集（如音频不在耳机上） |
| 0x33 | `CONTROLLED_BY_OTHER` | 控制权在其他会话 |
| 0x34 | `CANCELLED` | 已取消 |
| 0x7F | `INTERNAL_ERROR` | 设备内部错误 |
| 0x80–0xFE | 厂商自定义 | |

## 7.7 能力位（`features`，u32）

| 位 | 名称 | 含义 |
|---|---|---|
| 0 | `CALL_UPLINK` | 可采集上行 |
| 1 | `CALL_DOWNLINK` | 可采集下行 |
| 2 | `CALL_DUAL` | 可同时独立采集上下行（双轨） |
| 3 | `CALL_MIX` | 可输出混音 |
| 4 | `AMBIENT` | 非通话时可录麦克风 |
| 5 | `SPOOL` | 支持 `SPOOL` 交付（确认后释放） |
| 6 | `OFFLINE` | 支持 `ARCHIVE` 与无客户端时录音 |
| 7 | `AUTO_CAPTURE` | 支持自动通话录音策略 |
| 8 | `TIME_ANCHOR` | 提供设备时间锚点 |
| 9 | `COC` | 支持 L2CAP CoC |
| 10 | `MULTI_SESSION` | 支持多个同时存在的会话 |
| 11 | `SPOOL_VOLATILE` | `SPOOL` 的保留缓冲只在 RAM 中，断电或重启即丢失（5.4） |
| 12 | `CALL_NUMBER` | 报告通话对方的号码（5.12） |
| 13 | `SETTINGS` | 支持设备设置（3.11） |
| 14 | `DEVICE_STATE` | 报告各部分的电量、充电、佩戴和入盒状态（3.12） |
| 16–17 | 保留 | 译音回放、上行注入（1.x） |
| 18 | `NOISE_CONTROL` | 支持降噪控制：主动降噪、通透、上行降噪中的至少一项（3.10） |
| 19 | `ANC_DEBUG` | ANC 调试，只在调试固件中（3.13） |
| 20 | `RECORDING_NOTICE` | 支持通话录音提示（5.11） |

其余位保留。

## 7.8 权限位

见 6.7：0 `RECORD`、1 `STORAGE`、2 `CONFIGURE`、3 `ADMIN`。

## 7.9 编码

| 值 | 名称 | 标准编码 | 说明 |
|---|---|---|---|
| 0x01 | `PCM` | 是 | 仅用于调试 |
| 0x02 | `IMA_ADPCM` | 是 | 通用低算力编码 |
| 0x03 | `MSBC` | 是 | 通常为透传 |
| 0x04 | `CVSD` | 是 | 通常为透传 |
| 0x05 | `OPUS` | 是 | |
| 0x06 | `SPEEX` | 是 | 部分芯片已内置 |
| 0x07 | `LC3` | 否 | 保留：1.0 不得使用 |
| 0x80–0xFE | 厂商自定义 | 否 | 设备同时必须提供至少一种标准编码 |

客户端必须能解码全部标准编码。

## 7.10 采样率代码

| 代码 | 采样率 |
|---|---|
| 0 | 8000 Hz |
| 1 | 12000 Hz |
| 2 | 16000 Hz |
| 3 | 24000 Hz |
| 4 | 32000 Hz |
| 5 | 48000 Hz |

## 7.11 音轨布局、音源与帧时长

| 布局代码 | 名称 | 音源代码 | 名称 | 时长代码 | 帧时长 |
|---|---|---|---|---|---|
| 0 | `UPLINK` | 1 | 上行 | 0 | 7.5 ms |
| 1 | `DOWNLINK` | 2 | 下行 | 1 | 10 ms |
| 2 | `DUAL` | 3 | 混音 | 2 | 20 ms |
| 3 | `MIX` | 4 | 环境 | 3 | 40 ms |
| 4 | `AMBIENT` | 5 | 参考麦 | 4 | 60 ms |
| 5 | `ANC_MEASURE` | 6 | 误差麦 | | |

## 7.12 缺口原因（4 位）

| 值 | 名称 | 含义 |
|---|---|---|
| 0 | `UNKNOWN` | 原因未知 |
| 1 | `OVERFLOW` | 设备 RAM 缓冲（发送缓冲或 RAM 保留缓冲）已满 |
| 2 | `LINK` | 没有客户端连接（`LIVE` 模式） |
| 3 | `CONGESTION` | 链路拥堵，为保护通话而丢弃 |
| 4 | `CAPTURE_ERROR` | 采集或编码出错 |
| 5 | `TWS_SWITCH` | 主副耳切换期间没有采集到，或采集在另一只耳机上（5.8），可能补回 |
| 6 | `PAUSED` | 用户在设备上暂停 |
| 7 | `STORAGE_FULL` | 存储已满 |
| 8 | `SOURCE_LOSS` | 通话链路空口丢帧（透传时） |
| 9 | `NOT_RETAINED` | 设备已不再保存（补传时） |
| 10–15 | 保留 | |

## 7.13 段开始原因

| 值 | 名称 |
|---|---|
| 0 | `RECORDING_START` |
| 1 | `CALL_START` |
| 2 | `DOWNGRADE` |
| 3 | `CLIENT_REQUEST` |
| 4 | `ROUTE_RETURN`（音频回到耳机） |
| 5 | `SCO_CODEC_CHANGE` |
| 6 | `TWS_SWITCH` |
| 7 | `DEVICE_RESTART` |

## 7.14 段结束原因

| 值 | 名称 |
|---|---|
| 0 | `RECORDING_STOP` |
| 1 | `CALL_END` |
| 2 | `CONFIG_CHANGE` |
| 3 | `ROUTE_AWAY`（音频离开耳机） |
| 4 | `SCO_CODEC_CHANGE` |
| 5 | `CAPTURE_LOST` |
| 6 | `TWS_SWITCH` |
| 7 | `STORAGE_FULL` |
| 8 | `POWER` |

## 7.15 录音状态原因

| 值 | 名称 |
|---|---|
| 0 | `CLIENT` |
| 1 | `CALL_START` |
| 2 | `CALL_END` |
| 3 | `AUTO_POLICY` |
| 4 | `STORAGE_FULL` |
| 5 | `NO_CONTROLLER_TIMEOUT` |
| 6 | `POWER` |
| 7 | `ERROR` |
| 8 | `DEVICE_LOCAL`（用户在设备上操作） |

## 7.16 设置

| 值 | 名称 | 含义 |
|---|---|---|
| 1 | `EQ_PRESET` | 均衡器：预设 |
| 2 | `EQ_CUSTOM` | 均衡器：自定义 |
| 3 | `KEYS` | 点按、长按的功能 |
| 4 | `WEAR_DETECTION` | 摘下暂停 |
| 5 | `LOW_LATENCY` | 低延迟 |
| 6 | `MULTIPOINT` | 同时连接两台设备 |
| 7 | `AUTO_OFF` | 自动关机 |
| 8 | `PROMPT_VOLUME` | 提示音音量 |
| 9 | `PROMPT_LANGUAGE` | 提示音语言 |
| 10 | `NAME` | 蓝牙名称 |

其余值保留。单个厂商自有的功能使用 3.8。

## 7.17 均衡器预设

| 值 | 名称 | 含义 |
|---|---|---|
| 0 | `DEFAULT` | 厂商调校 |
| 1 | `BASS` | 增强低音 |
| 2 | `TREBLE` | 增强高音 |
| 3 | `VOCAL` | 人声 |
| 4 | `POP` | 流行 |
| 5 | `ROCK` | 摇滚 |
| 6 | `CLASSICAL` | 古典 |
| 7 | `JAZZ` | 爵士 |
| 8 | `ELECTRONIC` | 电子 |
| 255 | `CUSTOM` | 使用 `EQ_CUSTOM` |

## 7.18 手势（位）

| 位 | 名称 | 含义 |
|---|---|---|
| 0 | `TAP` | 单击 |
| 1 | `DOUBLE_TAP` | 双击 |
| 2 | `TRIPLE_TAP` | 三击 |
| 3 | `LONG_PRESS` | 长按 |
| 4 | `SWIPE_UP` | 上滑 |
| 5 | `SWIPE_DOWN` | 下滑 |

## 7.19 按键功能

| 值 | 名称 | 含义 |
|---|---|---|
| 0 | `NONE` | 无 |
| 1 | `PLAY_PAUSE` | 播放 / 暂停 |
| 2 | `NEXT` | 下一首 |
| 3 | `PREVIOUS` | 上一首 |
| 4 | `VOLUME_UP` | 音量加 |
| 5 | `VOLUME_DOWN` | 音量减 |
| 6 | `ASSISTANT` | 手机语音助手 |
| 7 | `LISTEN_MODE` | 切换听音模式（3.10） |
| 8 | `LOW_LATENCY` | 开关低延迟 |
| 9 | `RECORD` | 开始 / 停止录音 |

取值不超过 31。

## 7.20 设备动作

| 值 | 名称 | 含义 |
|---|---|---|
| 1 | `FIND` | 发声以便找到 |
| 2 | `FACTORY_RESET` | 恢复出厂 |

取值不超过 8。
