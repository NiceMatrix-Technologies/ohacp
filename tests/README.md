# tests — 跨模块测试

模块单测放在各模块自己的 `tests/` 目录；这里只放跨模块测试。`smoke/` 用于验证构建链路，`support/` 是各模块测试共用的工具。固件与手机端引擎的端到端测试依赖 App SDK，不在本仓库（[ADR-0016](../docs/adr/0016-app-sdk-closed-source.md)）。
