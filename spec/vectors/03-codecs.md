# 向量 03：编码 / Vectors 03: codecs

## IMA ADPCM

### 步长表 / Step table（89 项 / entries，下标 / index = `step_index`）

```
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17,
    19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
    337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
    5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
```

### 索引调整表 / Index adjustment table（下标为 4 位码值 / index = 4-bit code 0–15）

```
-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8
```

### 编码一个采样（参考算法）/ Encoding one sample (reference algorithm)

```
diff = sample - predictor; sign = 0
if diff < 0: sign = 8; diff = -diff
step = STEP[index]; code = 0; vpdiff = step >> 3
if diff >= step: code = 4; diff -= step; vpdiff += step
step >>= 1
if diff >= step: code |= 2; diff -= step; vpdiff += step
step >>= 1
if diff >= step: code |= 1; vpdiff += step
predictor = clamp16(predictor - vpdiff if sign else predictor + vpdiff)
code |= sign
index = clamp(index + INDEX[code], 0, 88)
```

解码时 `vpdiff = (step >> 3) + (code & 4 ? step : 0) + (code & 2 ? step >> 1 : 0) + (code & 1 ? step >> 2 : 0)`，其余相同。编码器和解码器的重建值必须逐采样一致。
The decoder computes `vpdiff` as above, the rest is identical; encoder and decoder reconstructions MUST match sample by sample.

### V9 一帧（16 个采样）/ One frame (16 samples)

输入：1 kHz 正弦，16 kHz 采样，幅度 8000，帧开始时编码器状态 predictor = 0、step_index = 0。
Input: 1 kHz sine, 16 kHz sampling, amplitude 8000; encoder state at frame start predictor = 0, step_index = 0.

| 项 / Item | 值 / Value |
|---|---|
| 输入采样 / Input samples | `[0, 3061, 5657, 7391, 8000, 7391, 5657, 3061, 0, -3061, -5657, -7391, -8000, -7391, -5657, -3061]` |
| 帧 / Frame（4 B header + 8 B data） | `00 00 00 00 70 77 77 77 ce 9b 19 52` |
| 解码输出 / Decoded output | `[0, 11, 41, 104, 240, 533, 1164, 2521, -1, -3093, -6002, -7136, -8166, -7230, -5810, -2970]` |

开头几个采样误差较大，这是 IMA ADPCM 从最小步长起步的正常现象；连续编码时下一帧帧头带上当前状态，误差不会重复出现。
The first samples have large errors because IMA ADPCM starts from the smallest step; in continuous encoding the next frame header carries the current state, so this does not repeat.
