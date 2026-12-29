<!-- SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors -->
<!-- SPDX-License-Identifier: Apache-2.0 -->
# 示例工程 / Example project

一副**合成耳机**的工程，用来练习 OpenANC Designer：声音都是算出来的，不代表任何真耳机，这里的参数不要编进产品。练习方法见[调试指南](../guide/tuning-guide.zh.md)第 6 节，或者直接运行 `tools/openanc-designer/practice.sh`。

- 5 次佩戴已经测好，其中第 4 次漏气；还有做通透要用的 `P<k>.csv` 和 `O.csv`。
- 存了 1 个设计版本，实测了前 4 次佩戴，做了 2 项保护测试。剩下的留给你做。
- `design.key` 是模拟固件的公开密钥，不是秘密。真的工程要用自己的。
- 由 `tools/openanc-designer/device/make_example.py` 生成。原始录音太大，没有放进来。

A **synthetic earphone** to practise with. Its sound is calculated and stands for no real earphone; never use its parameters in a product. See section 6 of the [tuning guide](../guide/tuning-guide.en.md), or run `tools/openanc-designer/practice.sh`. Five fittings are measured (the fourth leaks) and one design is saved; one check and two protection tests are left for you. `design.key` is the public key of the simulated firmware, not a secret. Made by `tools/openanc-designer/device/make_example.py`; the recordings are left out because of their size.
