# openanc-designer — OpenANC Designer

给方案商声学工程师用的主动降噪调试工具（[ADR-0014](../../docs/adr/0014-openanc-designer-and-debug-channel.md)，样稿 [`docs/mockups/openanc-designer/`](../../docs/mockups/openanc-designer/)）：样机戴在人工耳上测量各条声学通路 → 设计前馈、反馈、音乐补偿滤波器 → 装到样机上实测 → 导出 OpenANC 引擎（`dsp/ohacp_anc.h`）的参数，编进固件。
The ANC tuning tool for earphone makers: measure on an ear simulator, design, verify on the sample, export OpenANC engine parameters.

**第一次用？** 先看[调试指南](app/assets/guide/tuning-guide.zh.md)（[English](app/assets/guide/tuning-guide.en.md)）：要准备什么、固件怎么接、四步怎么做、效果不好时改哪里。没有耳机也能练习：在 App 的开始页打开[示例工程](app/assets/example/)，它会接上模拟的耳机。
New here? Read the [tuning guide](app/assets/guide/tuning-guide.en.md), and practise without hardware with the example project of the app.

| 部分 | 内容 | 状态 |
|---|---|---|
| `core/` | 计算核心（C99，双精度，接口全是定长结构，桌面 App 经 FFI 调用） | 可用 |
| `cli/` | 命令行 `openanc-designer`：读工程文件夹、设计、导出参数头文件和报告 | 可用 |
| `app/` | 桌面 App，Flutter（Windows、macOS），界面按样稿 | 四步都能走完：新建工程、连接样机、测量、设计、装到样机上实测、保护测试、导出；能用声卡录人工耳，能导入其他软件的测量文件。只在模拟的耳机和模拟的人工耳上测过 |
| `sound/` | 声卡录放（C，[miniaudio](../../third_party/miniaudio/)），只编进桌面 App | 可用；自动测试用的是模拟的声卡 |
| `package/` | 安装包：macOS 磁盘映像、Windows 安装程序，不用另装 Python | [发布页](https://github.com/NiceMatrix-Technologies/ohacp/releases/latest)可以下载；macOS 版已签名并经苹果公证，Windows 版没有签名，安装时系统会提醒 |
| `device/` | 用蓝牙连接样机：测量通路、装入设计试听、比较降噪前后、录下保护测试（协议 3.13，需要调试固件） | 可用；只在模拟的耳机上测过，还没有连过真耳机 |

## 计算核心 / Core（`core/include/oad.h`）

设计只用耳机自己同步采集的两条通路（ADR-0014 第 2 节）：

- **R**：外部噪声在误差麦与参考麦之间的传递（两路同时录）；
- **S**：喇叭到误差麦（耳机放扫频、同时录误差麦），在引擎注入反噪声的位置测量，已包含芯片的处理延迟。

| 模块 | 作用 |
|---|---|
| `oad_grid.c` | 对数频率网格；测量数据插值到网格（对数幅度、展开相位）；CSV `freq_hz,re,im[,coherence]` |
| `oad_tf.c` | 两路同步信号的传递函数估计（Welch 平均 H1）和相干性 |
| `oad_fit.c`、`oad_prob.c` | 双二阶级联拟合：极点半径有下限的极坐标参数（每个候选都稳定，不会出现积分器），逐级加入（多个起点取最好），Levenberg–Marquardt 精修，总增益闭式求解 |
| `oad_cap.c` | 带频段外增益上限的拟合，拟合后再按完整频率范围核对一遍；同时尽量不超过允许的抬升 |
| `oad_loop.c` | 反馈环：开环增益、相位 / 增益裕量、最大放大量、Nyquist 绕圈；误差麦处的预测降噪 |
| `oad_design.c` | 前馈拟合 −R/S；反馈拟合带通环形状 / S，再在**每一次佩戴**上满足裕量的前提下找最大环路增益；音乐补偿拟合 S |
| `oad_transparency.c` | 通透滤波器：让误差麦处的声级变化等于"不戴耳机 / 戴耳机"的差；只知道幅度，相位自由，反复拟合取最好的一次 |
| `oad_params.c` | 档位增益、量化、引擎参数检查（`ohacp_anc_params_ok()`），用量化后的数预测 |
| `oad_ear.c`、`oad_spectrum.c` | 人工耳的录音：1/6 倍频程的声级、和安静时的差、1 kHz 校准音、降噪关开前后的变化 |
| `oad_import.c`、`oad_table.c` | 其他测量软件的文件：认出列的含义、小数逗号和各种分隔符；不完整的文件一律不用 |
| `oad_quant.c` | 排序与分配增益（每级峰值相同；超出 Q2.29 范围的级只取放得下的部分），量化为 Q2.29，检查稳定和偏差 |

所有结果都是**由测量算出的预测**，不是实测；真实效果只能把参数装到耳机上测。

## 命令行 / Command line

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --target openanc-designer
openanc-designer path 录音.wav R1.csv     # 从双声道录音估计一条通路（声道 1 → 声道 2），不覆盖已有文件
openanc-designer howl 录音.wav            # 在保护测试的录音里找啸叫：声道 1 外侧麦克风，声道 2 内侧
openanc-designer check  工程文件夹        # 只读：检查工程文件和测量数据
openanc-designer design 工程文件夹        # 设计，结果写进 designs/<编号>/
```

工程文件夹（工具从不改动 `project.ini` 和 `measurements/`）：

| 文件 | 内容 |
|---|---|
| `project.ini` | 型号和设计参数，见下 |
| `measurements/R<k>.csv` | 第 k 次佩戴（1–8，编号不能缺）：外部噪声，误差麦 / 参考麦 |
| `measurements/S<k>.csv` | 第 k 次佩戴：误差麦 / 喇叭信号 |
| `measurements/P<k>.csv`、`O.csv` | 只有做通透时需要：戴着耳机（ANC 关）和不戴耳机时耳膜处的声级，只用幅度，两者要用同样的激励 |
| `imported/` | 导入的原文件副本 |
| `designs/<编号>/` | 每次设计一个新文件夹，不覆盖旧的：`anc_<id>.h`、`report.md`、`prediction.csv`、当时的 `project.ini` |

`P<k>.csv` 和 `O.csv` 由 App 用声卡测出时，第一行是 `# unit Pa`（校准过）或 `# unit FS`（没有校准），数值是 1/6 倍频程内的有效值。单位不同的文件不能一起用来设计通透，会直接报错。

测量文件每行 `freq_hz,re,im[,coherence]`，频率递增，必须覆盖整个设计频率范围。缺文件、数据损坏、范围不够都会直接报错，不会用剩下的部分继续设计。

```ini
name = NM-Buds L            # 型号；头文件里的标识符由它生成，也可以另写 id = nm_buds_l
rate_hz = 48000             # 低延迟通路的采样率
ff_sections = 6             # 前馈级数，0–6
ff_band_hz = 80 2000
fb_sections = 4             # 反馈级数，0 = 不用反馈（默认）
fb_band_hz = 80 800
music_sections = 3          # 音乐补偿级数，需要反馈
transparency_sections = 5   # 通透级数，0 = 不做（默认）
transparency_band_hz = 100 6000
phase_margin_deg = 30       # 每次佩戴都要满足；不能低于 30 度和 6 dB
gain_margin_db = 6
outside_gain_db = 6         # 频段外的增益最多比频段内高多少
out_limit_dbfs = -6
level = strong 1.0 1.0      # 档位：名称、前馈增益、反馈增益；第一行是 1 档（默认档）
level = medium 0.6 0.6
```

可以不写的说明和通过标准：`side`（`left` 或 `right`）、`chip`、`mics`（麦克风位置）会写进报告；`pass_reduction_db`、`pass_boost_db`、`pass_noise_dba`（默认 15、3、2）是装到耳机上实测时的通过标准：100 Hz–1 kHz 平均至少降多少、最多抬升多少、底噪最多增加多少 dB(A)。`pass_boost_db` 也是设计目标：先设计反馈，再让前馈补偿反馈在频段外放大的部分，使两者合起来在 40 Hz–10 kHz 内尽量不超过它（按各次佩戴的平均算，单次佩戴可能略超）。

注释以 `#` 开头，可以单独一行，也可以写在行尾（前面要有空格）。写错的键、重复的键、超范围的值都会报错并指出行号。其余可选的键：`grid_lo_hz`、`grid_hi_hz`、`grid_points`、`feedback_peak_db`。

`outside_gain_db` 管住频段外的增益，一直管到 0.1 Hz。戴着的耳机会漏低音，不限制时滤波器会在几赫兹处放大 40 dB 以上，走路的震动或风声就能让喇叭顶到限幅、触发引擎的保护。数值越小越稳，但频段内拟合越差；报告里能看到两者。

导出的头文件：

- 每个档位的滤波器都量化成引擎格式，并用**量化后的数**重新计算预测和稳定裕量；任何一档不满足裕量，整次设计都不导出。
- 文件里写明设计编号和测量数据的 SHA-256。在 `measurements/` 里依次对报告列出的文件执行 `sha256sum 文件… | sha256sum`，可以得到同一个值。
- 这是**调试版**：只能编进 `OHACP_CFG_DEV_MODE=1` 的固件，正式固件编译会报错。量产版由桌面 App 导出，要先在样机上通过 5 次佩戴的实测和 4 项保护测试；参数和调试版一样，只去掉这道限制，并写明实测结果。

## 连接样机 / With an earphone

样机要刷**调试固件**（`OHACP_CFG_ANC_DEBUG=1`，见 [firmware/README.md](../../firmware/README.md)）。需要一台有蓝牙的电脑、Python 3.9+ 和 `pip install bleak`；`openanc-designer` 放在 PATH 里，或用 `--designer` 指定。

```bash
openanc-designer key 工程文件夹                 # 每个工程一次：生成 design.key 和 design_key.h（编进调试固件）
D="python3 tools/openanc-designer/device/oad_device.py --ble"
$D bind  工程文件夹                             # 每个工程一次：把这台电脑绑定到样机
$D noise 工程文件夹 1                           # 第 1 次佩戴：外部音箱放噪声 → measurements/R1.csv
$D sweep 工程文件夹 1                           # 第 1 次佩戴：耳机自己放扫频 → measurements/S1.csv
                                                # 摘下重新戴好，对第 2、3 次佩戴重复
openanc-designer design 工程文件夹              # 有 design.key 时，同时写出签名的参数块 level<档>.anc
$D load  工程文件夹 1 level1                    # 装入第 1 号设计的 1 档，立即生效，重启后消失
$D compare 工程文件夹                           # 外部噪声不变，降噪关、开各录一次，比较误差麦处的声级
```

- 扫频默认从 −20 dBFS 开始，**先小声**，声音不够再用 `--level-dbfs` 提高；上限由固件决定。
- 有缺口、被来电打断、麦克风过载的测量不会被采用，也不会留下文件。原始录音存在 `recordings/`，任何测量都不会被覆盖。
- `design.key` 和 `device.json` 是密钥，只有本人可读；不要提交到代码仓库，也不要发给别人。
- `compare` 显示的是**这只耳机误差麦处**的变化，不是耳膜处的降噪量。

Development firmware only. `bind` and `key` once per project; for each fitting `noise` (external loudspeaker) and `sweep` (played by the earphone); `design` then also writes signed parameter blocks, `load` plays one until the earphone restarts, and `compare` measures the change at the inner microphone.

测量工具还有一种给桌面 App 用的方式：`oad_device.py --ble serve 工程文件夹` 一直保持连接，用标准输入输出传 JSON，格式见 `device/oad_serve.py`。

## 桌面 App / Desktop app（`app/`）

```bash
cd app
flutter pub get && dart run slang                 # 第一次，以及改了 lib/i18n/*.json 之后
tool/run.sh                                       # macOS：运行 App，示例工程接模拟耳机；加上工程文件夹就直接打开它
tool/test.sh                                      # 分析和测试；SHOTS=文件夹 时把每个页面存成图片
```

- Flutter 版本见仓库根目录的 `.fvmrc`。C 核心由 `hook/build.dart` 自动编译：macOS 要装 Xcode，Windows 要装 Visual Studio 的 C++ 工具。
- 文字在 `lib/i18n/`，中文和英文；跟随系统语言。
- 实测用第 1 档代表整个设计：降噪关、开各录一次噪声（10 秒）和安静（5 秒）。外侧麦克风听到的噪声要比安静时高 15 dB 以上，否则重测。
- 保护测试录 10 秒：200 Hz 以上、内侧麦克风比外侧大 10 dB 以上的单音算啸叫，最长不超过 100 毫秒，并且现场没有听到啸叫或破音，才算通过。100 毫秒是暂定的，要等真耳机实测后校准。
- **人工耳**：在“测量”页点“设置声卡”。被动隔音和主通路同时录，开放耳单独测一次。每个倍频程都要比安静时响 6 dB 以上，否则重测。设置存在这台电脑上，各工程共用；动过声卡增益、音箱音量或位置，开放耳和被动隔音都要重测。
- 接了人工耳，实测时也会录下耳膜处的变化。它只供参考，是否通过按耳机内侧麦克风判断。
- **导入文件**：频率响应（CSV、TXT、FRD：频率 + 实部、虚部，或幅度 dB、相位，或只有幅度）和双声道录音（WAV）。次级通路和主通路必须有相位；次级通路的相位随频率上升（延迟为负）时不接受。
- 重测时，旧文件移到 `replaced/<编号>/`，不删除。
- 建议（`lib/src/advice/`）：改设置的建议先在工程的副本上重新设计一遍，抬升因此达标，或平均降噪多 2 dB 以上，才会显示。判断标准还没有用真耳机校准过。
- App 附带两个程序：连接样机的 `oad-device` 和示例工程用的模拟耳机（`lib/src/device/programs.dart`）。开发时用环境变量 `OAD_PROGRAMS` 指定它们所在的文件夹；`tool/run.sh` 会准备好。

## 安装包 / Installers（`package/`）

```bash
package/macos.sh 输出文件夹        # OpenANC-Designer-<版本>-macos.dmg；要 Xcode、CMake、Python 3.14
package/windows.sh 输出文件夹      # OpenANC-Designer-<版本>-windows-x64.exe；在 Git Bash 里运行，要 Visual Studio、MinGW gcc、Inno Setup 6
```

- `programs.sh` 用 PyInstaller 把 `device/oad_device.py`、Python 和 `bleak` 打成一个文件夹，再编译模拟耳机，然后用 `check_programs.py` 真的测一次。Python 软件包的版本和校验值锁在 `requirements.txt`。
- 应用图标的原图是 `icon.svg`，改了以后运行 `icon.sh`。
- 用 python.org 的 Python 才能得到同时支持 Intel 和 Apple 芯片的程序；CI 用的就是它。
- 第三方许可证放在安装后的 `licenses/` 文件夹（macOS 在 App 的 `Contents/Resources/` 里）。
- macOS 签名和公证：设置 `SIGN_ID` 和 `NOTARY`，见 `macos.sh` 开头。CI 打的包没有签名；发布时用 `APP` 给它签名。
- `check_windows.sh` 安装、启动、测量再卸载，CI 每次都跑。

`package/` builds the installers for macOS and Windows; users need no Python. CI builds both on each change.

## 测试 / Tests

合成耳机（`core/tests/plant.c`：纯延迟乘短双二阶级联，响应精确已知，也能逐样本运行；形状是编的，不代表任何真实耳机）：

- `test_fit`：频段外增益上限在没有数据的低频也成立；传递函数估计与真值相差 < 0.5 dB、相干性 > 0.95；CSV 往返；已知 3 级级联能精确拟合回来（含负增益）；量化偏差 < 0.05 dB，排序与增益分配，放不下时报错。
- `test_design`：三次佩戴设计前馈、前馈 + 反馈，量化后装进**固件里的真实引擎**，与仿真耳机闭环运行；引擎实际的降噪与工具的预测在 100 Hz–1 kHz 内逐点相差 < 2 dB，反馈在每次佩戴上相位裕量 ≥ 30°、增益裕量 ≥ 6 dB，预测抬升最多超过标准 1 dB，引擎保护不触发。这项测试把工具的符号和环路约定与引擎绑在一起。
- `test_files`：SHA-256 标准向量、WAV（16 / 24 / 32 位、截断、格式不对）、工程文件的各种错误（上面的示例原样可用）、测量文件缺失或损坏、新设计的编号总比已有的大、不满足裕量的档位被拒绝。
- `test_export`：编译时用命令行设计一个合成耳机的工程，把导出的头文件编进测试，在真实引擎里逐档、逐次佩戴闭环运行（噪声里带很强的 8 Hz 震动），与预测对比；`export_guard` 检查正式固件不能编译这个头文件。

- `test_ear`：白噪声的声级误差 < 0.8 dB（50 Hz 处 < 2 dB）、房间嗡嗡声盖住一个倍频程时能看出来、校准音、降噪前后的变化。
- `test_import`：逗号、分号、制表符、空格、小数逗号、注释行和表头的各种写法都能读对；残缺的文件、没有相位、相位方向相反、单声道录音都能认出来。
- `test_sound`：声卡模块用只计时的假设备走一遍。
- `test_howl`：合成的录音里，啸叫的长度误差在几毫秒以内；手的动静、冲击声、外面的哨音、很小的声音都不算啸叫。
- `test_app`：桌面 App 的 JSON 接口格式正确，出错时说明是哪一步。
- `app/test/`：建议说的数字和真的改了以后一样、示例工程和指南能打开、修改 `project.ini`、读测量文件、识别漏气的佩戴、在真实核心上设计和存版本、连接辅助程序，用模拟耳机走完测量、实测和保护测试；声卡拔掉、没有声音、过载、太吵时的提示，导入的文件放到该放的地方；每个页面用中英文、两种窗口大小画一遍，文字不能放不下。

- `app/assets/example`：示例工程能读，每次佩戴的数据齐全。用 `device/make_example.py` 重新生成。
- `device/test_oad_device.py`：测量工具连接模拟的调试固件（真实的设备核心、协议和引擎，加合成耳机），走完绑定 → 测量 → 设计 → 签名 → 装入 → 比较；测出的通路与真值相差 < 1%（100 Hz 以下 < 2%），装入后的降噪与预测相差 < 2 dB；来电、丢帧、签名不对、换了耳机都要报错而且不留文件；模拟用手捂紧时反馈环路啸叫，引擎要自己停下，录音里能看出用了多久。

```bash
ctest -R tools_openanc_designer --output-on-failure
```
