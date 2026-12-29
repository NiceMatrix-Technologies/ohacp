# ADR-0003 GATT 承载：3 个特征 + 逻辑通道复用

**状态**：已接受，已实现

## 背景
参考方案草稿建议 8 个特征（DeviceInfo、Auth、Control、Event、AudioTX、AudioRX、Sync、TransportInfo）。低端固件的 GATT 句柄、RAM 和代码空间都很紧；同一连接上的多个特征共用同一个 ATT 承载，不会带来链路层优先级。

## 决策
一个 OHACP GATT 服务，3 个特征：
- `Info`：读。协议版本、最大消息长度、CoC PSM 等连接前需要的少量信息。
- `RX`：App → 耳机。写（需要确认时）/ 无响应写（音频、批量数据）。
- `TX`：耳机 → App。Notify。

控制、事件、音频、同步、鉴权作为逻辑通道在 `RX` / `TX` 上复用；L2CAP CoC 承载完全相同的帧。优先级由固件内调度器实现。

## 理由
- 固件只需维护 3 个句柄和一个发送队列，低端更省资源。
- GATT 与 CoC 共用一套分帧代码，切换承载无需改上层。
- 不用 Indication 做控制确认（每个连接事件只能确认一次，太慢），控制请求 / 响应由协议层的请求 ID 匹配。

## 后果
逻辑通道复用需要一个 1 字节链路包头；具体格式见 `spec/zh/02-transport.md`（英文版 `spec/en/02-transport.md`）。Service / 特征 UUID 一旦发布即为兼容性契约。
