# firmware — 耳机固件 SDK

可移植 C99 固件 SDK。方案商集成方式：把 `proto/` 与 `firmware/` 的源文件加入工程，提供一个 `ohacp_config.h`，实现 `platform/` 接口。

| 子目录 | 职责 |
|---|---|
| `include/ohacp/` | 对外 API |
| `core/` | 能力协商、会话、控制 / 事件、优先级调度、流控 |
| `storage/` | RAM 环形缓冲、保留缓冲、离线归档（Flash 日志） |
| `security/` | 绑定与会话鉴权 |
| `platform/<vendor>/` | 厂商适配，唯一允许出现厂商 API 的地方（开发板到位后加入） |
| `config/` | `ohacp_config.h` 模板 |

GATT 承载由平台实现（`ohacp_dev.h` 顶部的三个入口：收到写入、可以发通知、定时调用），可移植编码器在顶层 `codec/`；L2CAP CoC 承载只在规范里。

硬约束：不劣化通话；无 malloc；静态缓冲；定点运算；回调非阻塞；所有功能可编译期关闭。

## 状态（v1.0.45）

已实现，代码在 `core/`、`security/`、`storage/`：

- **会话层**：Info、HELLO、能力查询、状态查询；分包重组（按通道与 TAG）；绑定（物理确认）、鉴权、命令防篡改与防重放、失败锁定、解绑、恢复出厂。
- **录音主链路（`LIVE` 模式）**：
  - 开始 / 停止录音、更改配置、控制权获取与释放、时间同步；
  - 通话状态驱动的分段：通话开始 / 结束、音频路由离开 / 回到耳机、通话编码变化；
  - 采集：PCM 输入由核心编码（IMA ADPCM、PCM），编码帧输入直接转发（mSBC、CVSD 通话帧，或厂商 Opus / Speex 编码器输出）；采集调用从不等待；
  - 实时发送：每条消息最多攒 100 ms 的帧、逐帧加密、POSITION / TIME_ANCHOR、缺口（`OVERFLOW`、`CONGESTION`、`LINK`、`SOURCE_LOSS`、`CAPTURE_ERROR`）；
  - 链路变慢时：超过 1 s 的帧丢弃并报告缺口（实时延迟有上限），持续拥堵 2 s 自动降级，`BUFFER_STATE` 事件；
  - 断线重连后重新获取控制权：重发当前段、POSITION、`LINK` 缺口。
- **补传（`SPOOL` 模式，RAM 保留，`SPOOL_VOLATILE`）**：
  - 每个采集到的帧先存入 RAM 保留缓冲（`storage/ohacp_spool`），发送队列只存引用，不重复占内存；
  - 实时发送跟不上（超过 1 s）或断线时，跳过的帧不报缺口，留在缓冲里，客户端稍后用 `FETCH` 补传（通道 2，只用控制和实时剩下的带宽）；
  - 缓冲满时先释放已送达客户端的帧，从未送达的帧不覆盖；实在放不下的新帧记为 `OVERFLOW` 缺口；
  - `ACK_COMMIT`（含 `ACK_RANGE`）后立即释放；`LIST_RECORDINGS`、`GET_RECORDING_INFO`（段描述与 `RETAINED` 区间）、`FETCH` / `FETCH_CANCEL` / `FETCH_DONE`、`DELETE_RECORDING`；
  - 录音访问控制（规范 6.9）：创建时有 `STORAGE` 权限的绑定才能读；`GRANT_ACCESS`；解绑或恢复出厂后没人能读的录音立即删除。

- **离线录音（`ARCHIVE`，`OFFLINE`，ADR-0010，v1.0.42）**：
  - 平台提供 Flash 读、编程、擦除三个回调和区域大小后可用；没提供或区域不可用时不声明 `OFFLINE`，`START_RECORDING`（`ARCHIVE`）答 `UNSUPPORTED`；
  - 采集照旧只写 RAM 保留缓冲，`ohacp_dev_poll()` 里把数据搬到 Flash（按距上次调用的时间算，每 10 ms 最多 `OHACP_CFG_ARCHIVE_PROG_PER_POLL` 字节，不在临界区里写 Flash）；没搬完的数据不会被挤掉；
  - 断电重启后挂载 Flash 重建录音表：录音中断电的录音按已停止处理，最后一段的结束原因为 `POWER`；
  - `LIST_RECORDINGS`、`GET_RECORDING_INFO`（RAM 里没有的旧段从 Flash 读）、`FETCH`（RAM 里没有的帧从 Flash 读）、`ACK_COMMIT` 不删数据、`DELETE_RECORDING` 后才释放；
  - 精简索引（v1.0.49）：录完、已写进 Flash 的录音只占约 32 字节的索引项，默认最多 32 条（`OHACP_CFG_ARCHIVE_RECORDINGS`），读的时候再从 Flash 重建；
  - 腾出空间（v1.0.46）：App 没连上、也没在通话时，空闲空间低于预留（默认 50%）就删最早的已停止录音（不删最近一条），每删一条计数加 1，`GET_STATUS` 的 `STORAGE_LOST` 报告；通话中写满时没写进 Flash 的部分为 `STORAGE_FULL` 缺口，并发 `STORAGE_STATE`（已满）；
  - 擦除（删除、回收、超级块切换）只在没有通话音频时进行；
  - 可靠性（v1.0.72）：编程后立即回读核对，没写对就换一个扇区重写；擦除后核对整个扇区是空的，擦不干净的扇区不再使用；坏记录只丢它自己，后面的照常读；开机后从上次的位置继续轮流分配扇区，磨损均匀；
  - 访问集合（含 `GRANT_ACCESS`、解绑）写入 Flash，按绑定身份而不是绑定位号核对，新绑定复用旧位读不到旧录音。

- **自动通话录音（`AUTO_CAPTURE`，规范 5.9，v1.0.43）**：
  - `SET_CAPTURE_POLICY`（需要 `CONFIGURE` 权限）把策略交给平台的设置回调持久保存，重启后仍有效；恢复出厂时清除；
  - 通话音频来到耳机、且当前没有录音时，耳机自己开始录音（没有控制者），发 `RECORDING_STATE`（原因 `AUTO_POLICY`）；之后手机连上可以 `ACQUIRE_CONTROL`，或稍后用补传取回；
  - 规则（v1.0.46 写入规范 5.9）：每通电话一条录音，通话结束即停；通话结束前不受"没有控制者 10 分钟后结束"的限制；没有任何带 `STORAGE` 权限的绑定时不录；已有录音在进行时不另起；没有空间、或上一条还没发完时，通话期间一直重试，腾出来就开始录（v1.0.72；`ARCHIVE` 先按上面的规则腾空间）；
  - 一通电话只自动录一次：录音在通话中停止后，这通电话不再自动开始，左右耳切换后也一样（v1.0.88）。核心以状态回到空闲作为通话结束：通话中蓝牙断开又连上时，平台如果报了空闲，之后会当作新的一通。

**线程模型**：采集函数在音频任务里调用，其余在 BLE 任务里调用；两者不同时，在 `ohacp_dev_port_t` 里提供 `lock` / `unlock`（很短的临界区：最长一次采集块的编码时间，或一次对保留缓冲的扫描，16 KiB 缓冲约 200 条记录；读写 Flash 和加密都在临界区之外）。`tx_ready` 回调里不得同步回调 OHACP。

**资源**（`tools/size/size_report.sh`：按指令集编译、链接时去掉未用代码后 OHACP 在最小镜像中的占用，含 memcpy 等库函数；不是芯片实测）：

| 配置（Cortex-M0+，`-Os`） | 代码 | RAM（`ohacp_dev_t`） |
|---|---|---|
| 默认：`SPOOL`、`ARCHIVE`、自动录音开（16 KiB 保留缓冲、录音表 4 条、每条 4 段描述、最多 64 个 Flash 扇区），4 KiB 音频队列，2 个会话 | 38.5 KiB | 26.9 KiB |
| `OHACP_CFG_SPOOL_BYTES=0`（只有 `LIVE`） | 20.3 KiB | 8.1 KiB |
| 只有 `LIVE` 的小配置（2 KiB 队列、512 B 消息缓冲、1 个会话、2 个绑定位） | 20.1 KiB | 5.6 KiB |
| 最低档 `-DOHACP_PROFILE_NANO`（[ADR-0011](../docs/adr/0011-nano-profile.md)，能力页编译时生成） | 18.5 KiB | 4.5 KiB |
| 最低档 + 芯片 AES + 只转发通话编码帧（`OHACP_CFG_PCM_INPUT=0`） | 16.9 KiB | 4.1 KiB |

（v1.0.73 的数字。`OHACP_CFG_ARCHIVE=0` 约省 10 KiB 代码，`OHACP_CFG_AUTO_CAPTURE=0` 约省 0.7 KiB。各部分占多少、还能省多少见 [尺寸分析](../docs/research/2026-12-firmware-size.md)。）同样方法下 v1.0.8 为 20.0 KiB 代码、7.8 KiB RAM。保留缓冲的大小决定能补多长：双轨 16 kHz ADPCM 每秒约 17 KiB，单轨约 8.6 KiB。代码尺寸仍超过架构文档里 Nano 档"≤ 6 KiB"的设计目标，按现在的分析这个目标对规范 1.0 做不到，见[尺寸分析](../docs/research/2026-12-firmware-size.md)（待定）。

## 集成步骤

0. **选配**：用 [`tools/ohacp-configure`](../tools/ohacp-configure/README.md) 填入芯片还剩的代码空间、RAM、Flash 和硬件条件，生成 `ohacp_user_config.h`（[ADR-0012](../docs/adr/0012-integration-options.md)），编译时加 `-DOHACP_USER_CONFIG='"ohacp_user_config.h"'`。文件里写明还要做的构建步骤（硬件 AES、能力页），`OHACP_SELECTED_FEATURES` 是推荐的能力位。也可以像下面这样手动设置每个开关。
1. 把 `proto/src/`、`codec/src/`、`firmware/core/`、`firmware/security/`、`firmware/storage/` 的源文件加入工程；头文件目录为 `proto/include`、`codec/include`、`firmware/include`，以及你自己的 `ohacp_config.h` 所在目录（模板见 `config/ohacp_config.h`）。
2. 实现 `ohacp_dev_port_t`：时间、安全随机数、绑定存储、物理确认提示。要支持 `SPOOL`，在 `ohacp_config.h` 设 `OHACP_CFG_SPOOL_BYTES`，能力位声明 `SPOOL` 与 `SPOOL_VOLATILE`，`BUFFER_CAP.spool_bytes` 填同一数值。
   要支持 `ARCHIVE`（离线录音）：另外实现 `flash_read` / `flash_prog` / `flash_erase`，在 `ohacp_dev_cfg_t` 填 `flash_sectors`（含 2 个超级块扇区，不超过 `OHACP_CFG_ARCHIVE_MAX_SECTORS`，默认 64）、`flash_sector_size`、`flash_prog_unit`；区域专用，不能和程序、OTA、提示音重叠。`flash_read` 在通话中也会被调用（每次编程后回读），平台要保证它能和编程交替使用。扇区多于 64 时把几个物理扇区当一个"扇区"（擦除回调一次擦几个）。能力位声明 `OFFLINE`，`BUFFER_CAP.archive_bytes` 填（扇区数 − 2）× 扇区大小。**只有按 M0 测试 T5 验证过通话中写 Flash 不影响通话，才能声明 `OFFLINE`**（规范 1.5 原则 5）。录音表与 `SPOOL` 共用：设备上同时最多 `OHACP_CFG_SPOOL_RECORDINGS` 条录音。
   设备设置（`setting_load` / `setting_store`）：有持久存储的设备都要实现，录音编号靠它递增且断电不丢（规范 5.1，键 `OHACP_SETTING_RECORDING_ID`，5 字节）。编号每次预留 16 个，在来电响铃或拨号时写，通话中一般不写。平台做恢复出厂时不要擦掉这一项，调用 `ohacp_dev_factory_reset()` 即可，它只清该清的。没有实现时编号用随机数。
   要支持自动通话录音：实现 `setting_load` / `setting_store`（一个几十字节的设置项，只在客户端修改策略时写），能力位声明 `AUTO_CAPTURE`，并且有 `SPOOL` 或 `OFFLINE`。通话中写 Flash 的要求同上（规范 1.5 原则 5）。
3. 按 `ohacp/ohacp_dev.h` 顶部说明接入 BLE 事件：RX 写入调用 `ohacp_dev_on_rx()`，可以发通知时循环调用 `ohacp_dev_tx_next()`，定时调用 `ohacp_dev_poll()`。
4. 用户在耳机上确认绑定时调用 `ohacp_dev_bind_confirm()`。
5. 通话状态变化时调用 `ohacp_dev_set_call_state()`；音频任务里按 `ohacp_dev_capture_need()` 的要求调用 `ohacp_dev_capture_pcm()` 或 `ohacp_dev_capture_frame()`（混音、重采样由平台完成）。
6. 用[一致性测试](../tools/conformance/README.md)检查做好的耳机：电脑通过蓝牙连接耳机，按提示绑定、打电话，得到逐项结果。

所有调用都不阻塞，也不访问通话音频通路。

**降噪控制**（规范 3.10，[ADR-0013](../docs/adr/0013-noise-control.md)，`OHACP_CFG_NOISE_CONTROL=1`）：

- 芯片自带主动降噪 / 通透：实现 `port.noise_apply(listen, level)`，切换要渐变、不能打断音频；能力页声明 `NOISE_CAP`（`ANC` / `TRANSPARENCY` 位和档位数），能力位声明 `NOISE_CONTROL`。用户在耳机上按键切换时调用 `ohacp_dev_noise_local()`；芯片的 ANC 保护（失稳、麦克风异常）关掉 ANC 时调用 `ohacp_dev_anc_stopped()`。设置存在 `setting_load/store`（键 `OHACP_SETTING_NOISE`）。
- 通话上行降噪（`OHACP_CFG_NR_UPLINK=1`，加入 `dsp/src` 的源文件和 `dsp/include`）：在芯片自己的上行处理之后、通话编码之前调用 `ohacp_dev_uplink_process(d, pcm, n, rate)`（8 / 16 kHz，原地处理）；处理超时（错过音频时限）时调用 `ohacp_dev_uplink_overrun()`。规则：用户没打开时完全不处理（不加延迟）；打开从下一通电话开始生效（通话中不改变延迟）；通话中关闭立即渐变到直通；超时后停用并通知手机，直到用户重新打开。开启时延迟 16 ms，RAM 约 4 KiB。**芯片已有通话降噪时一般不要再叠加**，除非实测更好。
- 没有 ANC 硬件、但有逐样本低延迟通路的芯片（`OHACP_CFG_ANC_ENGINE=1`，`port.noise_apply` 设为 NULL）：在 `ohacp_dev_cfg_t` 填 `anc_params` / `anc_count`（每档一套，1 档在前）、`transparency_params` / `transparency_count`、`anc_rate_hz`，在低延迟通路里每个样本调用 `ohacp_dev_anc_process(d, 外侧麦, 内侧麦, 音乐)`，把返回值加到喇叭信号上。参数按耳机型号在人工耳上测量设计，编进固件；正式固件不经蓝牙接收参数；引擎的保护停下时自动通知 App（`ANC_STOPPED`）。见 `dsp/README.md`。**未经声学实测不得量产。**
- 只有确实能做到的功能才能声明：上行降噪位需要编进 `OHACP_CFG_NR_UPLINK`，主动降噪 / 通透需要 `noise_apply`，否则设备按 `UNSUPPORTED` 拒绝。

**ANC 调试**（规范 3.13，[ADR-0014](../docs/adr/0014-openanc-designer-and-debug-channel.md)、[ADR-0022](../docs/adr/0022-anc-debug-wire-format.md)，`OHACP_CFG_ANC_DEBUG=1`）：只用于调试固件，没有 `OHACP_CFG_DEV_MODE=1` 时编译报错。配合 [`tools/openanc-designer`](../tools/openanc-designer/README.md) 使用。

- 需要 OpenANC 引擎（`OHACP_CFG_ANC_ENGINE=1`）；测量还需要离线存储。加入 `dsp/src` 的全部源文件。
- 能力位声明 `ANC_DEBUG`；能力页加一个 `CODEC_CAP`：`PCM`，只含布局 `ANC_MEASURE`，只含低延迟通路的采样率，帧时长 10 ms。`cfg.anc_design_key` 填工程的设计密钥（`openanc-designer key` 生成的 `design_key.h`）。缺任何一样，HELLO 里都不会声明 `ANC_DEBUG`。
- **低延迟通路要一直运行**：听音模式关着时也要对每个样本调用 `ohacp_dev_anc_process()`，测量期间它返回扫频信号。通路停了，测量一秒后以 `ERROR` 结束。测量时不要放音乐。
- 48 kHz 时两路麦克风共 192 KB/s。打开这个开关后，帧长、消息长度和 Flash 写入速度的默认值会变大（见 `ohacp_config.h`）；`ohacp_dev_poll()` 的间隔不能超过 `OHACP_CFG_ANC_MEASURE_FRAMES` × 10 ms（默认 40 ms），保留缓冲要放得下这段时间的数据。跟不上时是缺口，不会伪装成完整的数据。
- 上限按喇叭设定：扫频峰值 `OHACP_CFG_ANC_MEASURE_PEAK_MAX`（默认 −12 dBFS），装入参数的输出限幅 `OHACP_CFG_ANC_LOAD_LIMIT_MAX`（默认 −6 dBFS）。
- 发布正式固件前确认 `OHACP_CFG_ANC_DEBUG` 和 `OHACP_CFG_DEV_MODE` 都是 0；一致性测试 3.13-1 会检查。

**通话录音提示**（规范 5.11，[ADR-0015](../docs/adr/0015-call-recording-notice.md)，`OHACP_CFG_RECORDING_NOTICE=1`）：

- 让对方听到（`NOTICE_CAP` 的 `UPLINK`）：在芯片自己的上行处理之后、通话编码和上行采集之前调用 `ohacp_dev_uplink_process(d, pcm, n, rate)`（和上行降噪是同一个入口，8 / 16 kHz，原地处理）。让佩戴者听到（`LOCAL`）：在喇叭之前对佩戴者听到的通话声音调用 `ohacp_dev_downlink_process()`。两处都只做定长计算，不等待。
- 提示音频：App 写入时实现 `port.notice_read / notice_write`（一段，最长 `OHACP_CFG_NOTICE_MAX_MS`，8 kHz ADPCM 每秒约 4.2 KB；`notice_write` 只在没有通话时调用，`off == 0` 时擦除），能力页声明 `WRITABLE`；也可以在 `cfg.notice_builtin` 里放一段固件内置的提示。开关存在 `setting_load/store`（键 `OHACP_SETTING_NOTICE`）。
- 播放时 `ohacp_dev_poll()` 从存储里预取音频（默认 10 帧，200 ms），提示期间至少每 100 ms 调用一次。
- 规则：录音优先于提示。提示从不推迟或结束录音；1 秒内播不出来（没有音频、上行入口没被调用）就放弃这次提示，照常录，并把结果通知 App。只能本地播放的设备也照常录，App 要告诉用户对方听不到。
- 尺寸（编译估算）：代码约 3.0–3.7 KiB，RAM 约 1.2 KiB（其中预取缓冲 840 字节）。

**对方号码**（规范 5.12，[ADR-0018](../docs/adr/0018-call-number.md)，`OHACP_CFG_CALL_NUMBER=1`）：

- 平台从免提协议得到号码时调用 `ohacp_dev_set_call_number(d, 方向, 号码, 长度)`：来电用 `+CLIP`（要先发 `AT+CLIP=1`），去电在接通前后查询 `AT+CLCC`。早于或晚于接通都可以；第二个来电（`+CCWA`）的号码不要传。
- **不要把本机号码当成对方号码**：Android 上没有接入系统通话管理的网络通话，`AT+CLCC` 返回的是用户自己的号码（AOSP `HeadsetStateMachine.processAtClcc`）。连接后用 `AT+CNUM` 查一次本机号码，按数字比较（忽略国家码前缀），相同就不要传。
- 能力位声明 `CALL_NUMBER`。号码随录音保存，加密后只发给有权读取这条录音的 App。平台自己的日志里也不要打印号码。
- 尺寸（编译估算）：代码约 1.0 KiB，RAM 152 字节。

**耳机设置、状态和动作**（规范 3.11、3.12，[ADR-0019](../docs/adr/0019-device-settings.md)，`OHACP_CFG_SETTINGS=1`）：App 能直接管理耳机，不需要另做 App。

- 能力页（`ohacp_caps_t`）里填支持什么：`settings` 是一串条目（编号、长度、可选范围，格式见规范 3.11 和 `ohacp_msg_settings.h`），`actions`、`find_parts` 是查找耳机和恢复出厂。能力位声明 `SETTINGS`、`DEVICE_STATE`。只声明真正能做到的，App 照着显示。设备上不再检查这张表写得对不对：在电脑上运行 `tools/caps-page`，或用一致性测试检查。
- 值由平台保存和执行：实现 `port.dev_setting_get` / `dev_setting_set`。核心已经检查过权限、取值和通话状态，传进来的一定是声明过的值。执行时不能打断声音。
- 佩戴者在耳机上改了设置，调用 `ohacp_dev_setting_changed(d, 编号)`；电量、充电、佩戴、入盒变化时调用 `ohacp_dev_set_state()`（开机也调一次，由主耳报告两只的状态）。
- `port.dev_action`：查找耳机时声音由小到大，最长一分钟，来电或戴上时自己停；恢复出厂时清除平台自己的内容（核心的绑定和录音此前已经清除，响应也已发出）。
- 两只耳机的设置由核心保持一致。平台自己已经同步的，再收到相同的值不会重复执行。
- 尺寸（编译估算）：代码约 1.8–2.2 KiB，RAM 8 字节，设置表是常量，放在 Flash 里。

**日期时间**（规范 5.9）：App 连上后会给耳机对时。耳机有时钟芯片，或能从手机读到时间时，可以调用 `ohacp_dev_set_utc()`。对时之前录的，在重启之前对上时就会补上日期。

**左右两只耳机**（规范 2.2、5.8，[ADR-0017](../docs/adr/0017-tws-role-switch.md)，`OHACP_CFG_TWS=1`，接口在 `ohacp/ohacp_dev_tws.h`）：

- 两只耳机都运行核心，`device_id` 相同，`component` 填左 / 右；BLE 身份地址、配对密钥、GATT 表必须相同。做不到就不要打开这个开关，每只用自己的 `device_id`。
- 平台要接的五处，都在 BLE 任务里调用，都不阻塞：

| 平台事件 | 调用 | 以杰理 SDK 为例（按公开文档，未在开发板上验证） |
|---|---|---|
| 两只耳机连上 / 断开 | `ohacp_dev_tws_link(d, 1 / 0)` | TWS 连接、断开事件 |
| 收到另一只发来的数据 | `ohacp_dev_tws_receive()` | `tws_api_send_data_to_sibling` 对端的接收回调（转到 BLE 任务） |
| 核心要发数据 | 实现 `port.tws_send`：放得下就拷贝并返回 0，放不下返回非 0，核心稍后再发 | `tws_api_send_data_to_sibling`（每条最多 512 字节，核心最多用 168） |
| 开机确定角色、之后角色变化 | `ohacp_dev_tws_role(d, 主 / 副)`；变成副耳时断开手机的 BLE | `TWS_EVENT_ROLE_SWITCH` |
| 准备切换（可选） | 主耳上每隔几毫秒调用 `ohacp_dev_tws_prepare()`，返回 1 后马上切换，最多等 300 ms | `TWS_EVENT_ROLE_SWITCH_START` |

- 通话状态照旧用 `ohacp_dev_set_call_state()`：通话音频到了新主耳就在那只上调用，先于或晚于角色变化都可以。旧主耳先报告角色变化，再报告自己这边没有通话了。
- **耳机间的数据通道必须加密**：里面有绑定密钥。
- 设置项多一个 `OHACP_SETTING_TWS`（11 字节），每只耳机各存自己的，不要互相复制。
- 核心做的事：绑定、自动录音策略、降噪设置、录音提示开关两边保持一致（分开时各自改过的，以较新的为准）；录音中每秒把状态告诉副耳；切换后在新主耳上接着录同一条，中间的空档是 `TWS_SWITCH` 缺口；各自采集的音频留在各自的缓冲和 Flash 里；手机确认收齐后，另一只上的那部分也会删除。
- 录音提示的音频不在两只之间复制：App 只写到了当时连着的那只。开关开着而新主耳没有音频时，照常录，结果报告为"没有音频"。
- 尺寸（编译估算）：最低档多约 3.5–4.2 KiB 代码、72 字节 RAM；其他功能全开时多约 6.2–7.2 KiB 代码、224 字节 RAM。

HELLO 里的能力位会按编译结果过滤：没编进去的 `SPOOL` / `SPOOL_VOLATILE`、`MULTI_SESSION`（只有 1 个会话）、`TIME_ANCHOR`（没有采集时间）不会声明，即使 `cfg.features` 里填了。
