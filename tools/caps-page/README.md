# caps-page — 能力页预生成 / capabilities page generator

最低档（[ADR-0011](../../docs/adr/0011-nano-profile.md)）固件用 `OHACP_CFG_CAPS_PAGE` 时，`GET_CAPABILITIES` 直接发编译时生成好的字节，设备端不链接 TLV 写入代码（约省 0.4 KiB）。

1. 写一个 `void ohacp_caps_fill(ohacp_caps_t *c)`（固件和本工具共用同一个源文件，两边不会不一致），示例见 `caps_example.c`。有耳机设置时，`c->settings` 指向一个常量表；本工具会检查表的内容。
2. 在电脑上编译并运行本工具，输出 `ohacp_caps_page.h`：
   `cc tools/caps-page/caps_page.c your_caps_fill.c proto/src/*.c -Iproto/include -o caps-page && ./caps-page > ohacp_caps_page.h`
3. 固件里 `cfg.caps` 照旧指向用 `ohacp_caps_fill` 填好的结构（设备选配置时要用），另外设 `cfg.caps_page = ohacp_caps_page`、`cfg.caps_page_len = sizeof ohacp_caps_page`。

When `OHACP_CFG_CAPS_PAGE` is set, GET_CAPABILITIES sends bytes generated at build time from the same `ohacp_caps_fill()` the firmware uses, so the TLV writer is not linked.
