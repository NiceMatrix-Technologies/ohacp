# 参与贡献 / Contributing

感谢关注 OHACP！协议 1.0 已经发布，现在最需要的是真实芯片上的适配和实测数据。

*English summary: issues, measurements, protocol reviews, chip ports and code are welcome. Code is Apache-2.0, the spec is CC BY 4.0. Every commit must be signed off under the Developer Certificate of Origin (`git commit -s`). Follow the C rules below and keep calls safe.*

## 现在就可以参与的方式

1. **提交实测数据**：通话（eSCO）进行中 BLE 的持续吞吐、通话 + TWS + BLE 同时工作时的空闲 RAM、MTU / DLE 支持情况。请使用"实测报告"Issue 模板，注明芯片型号、SDK 版本、手机型号与系统版本、测试条件。
2. **认领芯片适配**：使用"芯片适配"Issue 模板，说明芯片、SDK 获取方式、上下行采集点是否可用。
3. **改进协议**：发现规范的问题，或者想在 1.x 里增加功能，请提 Issue 或讨论（已发布的内容只增不改）。
4. **报告问题**：使用"问题报告"模板。

较大的改动（新模块、协议变更、芯片适配）请先开 Issue 讨论再提交 PR。

## 授权与签署（DCO）

- 你提交的代码以 [Apache-2.0](LICENSE) 授权，对 `spec/` 的修改以 [CC BY 4.0](spec/LICENSE) 授权。
- 不需要签 CLA。每个提交都要按 [Developer Certificate of Origin 1.1](https://developercertificate.org/) 签署：使用 `git commit -s`，提交信息末尾会自动加上 `Signed-off-by: 姓名 <邮箱>`，且要与提交作者一致。签署即表示你有权以上述许可提交这些内容。忘记签署时：`git rebase --signoff origin/main` 后强制推送 PR 分支。CI 会检查每个提交。
- 新源文件开头需要加许可证头（CI 检查，`tools/ci/check_spdx.sh`）：

  ```c
  /*
   * SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
   * SPDX-License-Identifier: Apache-2.0
   */
  ```
- 不要提交你无权授权的代码，例如厂商 SDK 源码、受 NDA 保护的资料、许可证不兼容的第三方代码。第三方代码只能放在 `third_party/` 并保留原始许可证。

## 工程规则

### 通用
- 一个文件一个职责，超过 300 行或职责混杂就拆分；复用现有模块，不做平行实现。
- 提交前自查 diff；不提交密钥、令牌、内部主机名、服务器路径或客户数据。
- 厂商芯片 SDK 只能以编译好的二进制形式提交，不提交源码。

### 固件 C 代码（`proto/`、`firmware/`）
- C99；无动态分配；静态缓冲；定点运算；回调非阻塞；功能可编译期关闭。
- 不劣化通话、TWS 和配对：任何失败只能变成录音缺口，不能阻塞通话。
- 线格式按字节显式序列化（小端），不使用位域或结构体打包。
- 厂商 API 只出现在 `firmware/platform/<vendor>/`。
- 资源数字（代码、RAM、栈、CPU、吞吐、功耗）必须注明芯片和固件版本；估计值必须标为估计。

### 测试
- 每个改动附带对应模块的测试；解析外部输入的代码要有模糊测试。
- 主机测试：`cmake -S . -B build -G Ninja && cmake --build build && ctest --test-dir build`
- 硬件测试由持有样机的人执行，请在 PR 或 Issue 中附测试步骤与结果。

## 版本与提交

- 每个克隆先执行一次 `tools/version/install_hooks.sh`。
- 代码变更由钩子自动把 `version.yaml` 的 patch +1、在提交标题加上 `v<version>`（不打标签，标签只用于人工确认的正式发布）；文档变更（`*.md`、`docs/`）不改版本。
- 每个版本在 `changelog/v<version>.md` 写一条记录，列出受影响的模块。
- 线格式、GATT UUID、能力位、存储格式、确认语义属于兼容性契约，修改前请先开 Issue 讨论兼容性与迁移。

## 行为准则

尊重他人，就事论事，对新人友好。
