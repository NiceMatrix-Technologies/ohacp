# ohacp-configure — 集成选配 / integration options

方案商告诉工具芯片还剩多少资源，工具选出放得下的固件功能，生成 `ohacp_user_config.h`（[ADR-0012](../../docs/adr/0012-integration-options.md)）。空间多就多选高级功能，空间少就少选；核心部分（绑定、加密、分段与缺口、断线恢复、实时上传）始终保留。
Tell the tool what the chip has left; it picks the firmware features that fit and writes `ohacp_user_config.h`.

```bash
python3 tools/ohacp-configure/ohacp_configure.py my_chip.json -o ohacp_user_config.h --report report.json
# 编译固件时 / when building the firmware:
#   -DOHACP_USER_CONFIG='"ohacp_user_config.h"'
```

只需要 Python 3.9+，不需要安装别的包。/ Python 3.9+ only.

## 芯片资源 / Chip profile

`presets/` 里是四个档位的示例（不是具体芯片），照着改：

```json
{
  "name": "my-earbud",
  "arch": "rv32imc",              // cortex-m0plus、cortex-m4、rv32imc（尺寸表里有的）
  "code_kib": 48,                  // 留给 OHACP 的代码空间
  "ram_kib": 40,                   // 留给 OHACP 的静态 RAM（含音频缓冲）
  "flash_audio_kib": 256,          // 留给离线录音的 Flash；0 = 没有
  "flash_sector_kib": 4,
  "hw_aes": true,                  // 芯片有 AES 硬件
  "capture": {"uplink": true, "downlink": true, "dual": true, "mix": true,
              "pcm": true},        // pcm: 能拿到 PCM 编码；false = 只转发通话编码帧（mSBC / CVSD）
  "capture_timestamps": true,      // 平台能给出采集时间
  "settings_store": true,          // 有地方存设置（自动录音策略、降噪设置、录音提示开关、耳机设置）
  "hfp_number": true,              // 免提协议能给出对方号码（+CLIP、+CLCC）
  "chip_anc": true,                // 芯片有主动降噪 / 通透硬件（由 App 切换）
  "tws": true,                     // 左右两只耳机，芯片会切换主副耳，且两只之间有加密的数据通道（ADR-0017）
  "uplink_pcm": false,             // 平台能把通话上行 PCM 交给 OHACP 处理（上行降噪、通话录音提示让对方听到）
  "downlink_pcm": false,           // 平台能把佩戴者听到的通话 PCM 交给 OHACP（通话录音提示让佩戴者听到）
  "anc_path": false                // 没有 ANC 硬件，但有逐样本的低延迟麦克风到喇叭通路（OpenANC 引擎）
}
```

## 结果 / Output

- 控制台：每项功能选没选、原因、占用（字节）。原因：`fits` 放得下，`forced` 强制打开，`code` / `ram` 放不下，`needs:<条件>` 硬件条件不满足，`requires:<功能>` 依赖没选，`excluded` 被 `--without` 去掉，`planned` 还没实现。
- `ohacp_user_config.h`：开关和尺寸、`OHACP_SELECTED_*` 标记（编译时检查，手改坏了会报错）、推荐的能力位 `OHACP_SELECTED_FEATURES`（在芯片上逐项验证后填入 `ohacp_dev_cfg_t.features`）。文件开头的注释写明还要做的构建步骤：
  - `hw_aes`：`proto/` 加 `-DOHACP_AES_EXTERNAL` 编译，并提供芯片 AES 的两个函数（`ohacp_crypto.h`）；
  - 代码空间紧、这样能多放下功能时，会打开 `OHACP_CFG_CAPS_PAGE`：编译前用 `tools/caps-page` 生成能力页，约省 0.6 KiB。
- 功能按 `firmware/config/ohacp_features.json` 里的顺序逐项加入，前面的优先：先保录音可靠，再是离线和自动录音、对方号码、降噪、耳机设置、录音提示。
- `--report`：同样内容的 JSON。
- `--with ID` / `--without ID`：强制打开或去掉某项；强制的放不下时返回错误（加 `--force` 仍写出文件）。

## 尺寸是怎么来的 / Where the numbers come from

`firmware/config/ohacp_feature_sizes.json`：在 Mac 上用 `arm-none-eabi-gcc` / `riscv-none-elf-gcc`（`-Os`、`--gc-sections`）把最小镜像（`tools/size/size_link.c`）按功能表顺序逐项打开后编译链接，记录每项的代码和 RAM 增量。**是编译估算，不是芯片实测**：原厂编译器、优化选项、链接方式不同，结果会不同。用工具结果做初选，最后以你自己工具链编出的映像为准。

功能或代码改了之后重新生成（需要嵌入式 GCC）：

```bash
python3 tools/ohacp-configure/ohacp_configure.py measure
```

## 测试 / Tests

`python3 -m unittest discover -s tools/ohacp-configure`（ctest 里叫 `tools_ohacp_configure`）：档位示例的选择结果、空间越大选得越多、核心放不下时报错、依赖规则、功能表与 `ohacp_config.h` 和注册表一致、每个生成的配置都能编译固件、改坏的配置编译失败。
