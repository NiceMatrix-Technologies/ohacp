# Example Earphone, design 1

**Everything below is predicted from the measurements. Nothing has been measured on the earphone with these parameters.**

- Side: left
- Chip: simulated
- Microphones: outer, inner
- To pass when measured: at least 15 dB mean reduction 100 Hz-1000 Hz, at most 3 dB amplification, at most 2 dB(A) more noise

## Predicted change at the error mic

| Level | Fitting | Mean 100 Hz-1000 Hz | Largest amplification |
|---|---|---|---|
| 1 strong | 1 | -29.3 dB | +3.7 dB at 20 Hz |
| 1 strong | 2 | -37.3 dB | +4.9 dB at 21 Hz |
| 1 strong | 3 | -22.3 dB | +3.1 dB at 29 Hz |
| 1 strong | 4 | -10.6 dB | +2.2 dB at 75 Hz |
| 1 strong | 5 | -32.1 dB | +5.0 dB at 20 Hz |
| 2 medium | 1 | -21.3 dB | +4.0 dB at 20 Hz |
| 2 medium | 2 | -18.1 dB | +3.6 dB at 25 Hz |
| 2 medium | 3 | -13.8 dB | +2.0 dB at 47 Hz |
| 2 medium | 4 | -7.1 dB | +1.4 dB at 100 Hz |
| 2 medium | 5 | -19.8 dB | +3.9 dB at 22 Hz |
| 3 wind | 1 | -17.3 dB | +4.6 dB at 3294 Hz |
| 3 wind | 2 | -16.3 dB | +4.1 dB at 3294 Hz |
| 3 wind | 3 | -14.2 dB | +3.7 dB at 3354 Hz |
| 3 wind | 4 | -8.6 dB | +3.0 dB at 3354 Hz |
| 3 wind | 5 | -16.9 dB | +4.4 dB at 3294 Hz |

## Filters

| Filter | Sections | Fit error in its band |
|---|---|---|
| Feedforward, 80-2000 Hz | 6 | 23.5 % |
| Feedback, 80-800 Hz | 4 | 39.1 % |
| Music model | 3 | 1.0 % |
| Transparency, 100-6000 Hz | 5 | 1.4 dB RMS |

Gain outside the band of a filter (not the music model): at most 6 dB above the gain inside, from 0.1 Hz up.

Largest deviation by rounding to the engine format: 0.0008 dB. Output limit -6 dBFS.
Load at level 1, calculated from the filter count: 4.4 million multiply-accumulates per second.

## Stability of the feedback, worst fitting

Required: phase margin 30 degrees, gain margin 6 dB, on every fitting.

| Level | Phase margin | Gain margin | Fitting |
|---|---|---|---|
| 1 strong | 30.0 degrees | 6.2 dB | 1 |
| 2 medium | 49.9 degrees | 10.6 dB | 1 |
| 3 wind | 30.0 degrees | 6.2 dB | 1 |

## Measurements

SHA-256 of the list below: `465b72b691503fc42dcaa66b1b8c3a603f362bdf1de51069f6764d313927d822`

| File | Lowest coherence, 100 Hz-1000 Hz | SHA-256 |
|---|---|---|
| R1.csv | 1.00 | `e798564d12231958326377944bd2f26de84ae8b72a94ca8dcc8f74d866f79f09` |
| S1.csv | 1.00 | `72266ce266885c5c406c7f6e1e1d0d902169e113cab6928af51192d5c8e03596` |
| R2.csv | 1.00 | `ed45cae10c98aa30bf5c87e0129f7a19f53d158cf2418058be4d763f0d8bccd7` |
| S2.csv | 1.00 | `6633dc39537cc281707a126e95b4deca9bb8ca0093cd00ee6c46b87d233b7b31` |
| R3.csv | 1.00 | `8276707b1b2fa5ffacbb948b7711c922f402852624923812bdb789b96c8a77c4` |
| S3.csv | 1.00 | `5e9b38f734c757c81a4986f52424b6082f1fbfb1ebac3d9d73a99b39d58fdb4f` |
| R4.csv | 1.00 | `a24beaa7b61411509b732693fa3474126dc10706e747553f22ed26a274c51f49` |
| S4.csv | 1.00 | `62648cbc91abb12f1a550255d41d9224032661ae1f455d569f8ea3db1b736271` |
| R5.csv | 1.00 | `4cbd9b18b49aa90bde70bb78d187b6400b5372dcf4a674deff9889b777c2c71d` |
| S5.csv | 1.00 | `5f141f3b006328a8a89419b752c388bb53b1f9385e671b30474bdb86d3b64ec7` |
| O.csv | - | `6a9ed706dab2b5792d52a3d6152a1daae7d91d7b4a34a2cf8dd6b793e16f23ac` |
| P1.csv | - | `3d25c8062ff4d4f54451fe8b9dcdd18aa6a016c35417541d7706496e12015ef3` |
| P2.csv | - | `3d25c8062ff4d4f54451fe8b9dcdd18aa6a016c35417541d7706496e12015ef3` |
| P3.csv | - | `3d25c8062ff4d4f54451fe8b9dcdd18aa6a016c35417541d7706496e12015ef3` |
| P4.csv | - | `3d25c8062ff4d4f54451fe8b9dcdd18aa6a016c35417541d7706496e12015ef3` |
| P5.csv | - | `3d25c8062ff4d4f54451fe8b9dcdd18aa6a016c35417541d7706496e12015ef3` |
