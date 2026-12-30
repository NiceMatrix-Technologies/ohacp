# third_party — 第三方代码

每个第三方组件一个子目录，保留原始许可证与版权声明，并在本文件登记名称、版本、来源和许可证。引入前需评审许可证：只接受与 Apache-2.0 兼容的许可证（如 Apache-2.0、BSD、MIT、Zlib），不接受 GPL / LGPL 等会约束量产固件的许可证。

固件和协议代码里没有第三方源码。例外都只用于桌面工具：下面的声卡库和 Flutter 的工程模板。

| 组件 | 版本和来源 | 用途 | 许可证 |
|---|---|---|---|
| [`miniaudio/`](miniaudio/) | 0.11.26，<https://github.com/mackron/miniaudio>，`miniaudio.h` 原样，SHA-256 `6b376c7fbb1352ba1e0e432ab66069b335ea9405e45cb6c30b97ef0f3c9c3e0e` | OpenANC Designer 的声卡录放（`tools/openanc-designer/sound/`） | 公共领域或 MIT-0，任选 |

## 桌面工具用到的软件包

只用于 `tools/openanc-designer/app`（在电脑上运行，不进固件），由 `pubspec.lock` 锁定版本，不复制源码：

| 软件包 | 用途 | 许可证 |
|---|---|---|
| Flutter、`material_ui`、`file_selector`、`path`、`markdown`、`ffi`、`hooks`、`code_assets`、`native_toolchain_c` | 界面、选择文件、编译和调用 C 核心 | BSD-3-Clause |
| `slang`、`slang_flutter` | 多语言文字 | MIT |

`tools/openanc-designer/app/macos/` 和 `windows/`由 `flutter create` 生成，改动很少，保留 Flutter 的许可证：[`flutter/LICENSE`](flutter/LICENSE)（BSD-3-Clause，Copyright 2014 The Flutter Authors）。

## Python 工具用到的软件包

`tools/conformance` 和 `tools/openanc-designer/device` 连接真耳机时需要 [`bleak`](https://github.com/hbldh/bleak)（MIT），由使用者自己安装，不在本仓库里。其余只用 Python 标准库。

OpenANC Designer 的安装包带有下面这些程序，版本锁在 `tools/openanc-designer/package/requirements.txt`，许可证原文随安装包一起交付：

| 软件 | 许可证 |
|---|---|
| Python | PSF-2.0 |
| `bleak`、PyObjC（macOS）、`winrt-*`（Windows） | MIT |
| `typing-extensions`（Windows） | PSF-2.0 |
| PyInstaller 的启动程序 | GPL-2.0，附带例外：打包出来的程序不受 GPL 约束 |
| Microsoft Visual C++ 运行库（Windows） | Visual Studio 许可条款允许随程序分发 |
