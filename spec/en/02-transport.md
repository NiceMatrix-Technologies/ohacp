# 2. Transport

> OHACP protocol 1.0 · Released 2026-12-29 · [中文](../zh/02-transport.md)

## 2.1 GATT service

A device MUST expose one primary OHACP service with three characteristics (UUIDs in 7.1):

| Characteristic | Properties | Permissions | Direction and use |
|---|---|---|---|
| `Info` | Read | **Encrypted link required** | Version and device identity (2.3) |
| `RX` | Write, Write Without Response | **Encrypted link required** | Link packets, client → device |
| `TX` | Notify | **Encrypted link required** (including the CCCD write) | Link packets, device → client |

- All three characteristics require an encrypted link: the first access from an unpaired phone makes the operating system start BLE pairing (6.2). `Info` is encrypted too, so that strangers who have not paired cannot read `device_id` to track the user.
- All logical channels (2.5) are multiplexed over `RX` / `TX`. A device MUST NOT require clients to use any other characteristic.
- A device SHOULD NOT carry OHACP data in Indications; reliability comes from the BLE link layer and the protocol.

## 2.2 Discovery

- During normal operation (including while connected to the phone over Classic Bluetooth and during calls) a device MUST be connectable over BLE and MUST include the 128-bit OHACP service UUID in its advertising data or scan response.
- The advertising interval is chosen by the device for power; ≥ 200 ms when idle is recommended.
- iOS clients SHOULD also use `retrieveConnectedPeripherals(withServices:)` to find devices already connected by the system or another app.
- Clients MUST NOT use the device name or Bluetooth address as the device identity; identity is `device_id` (2.3).

### TWS

- A TWS pair is one logical device; both earbuds MUST report the same `Info.device_id`.
- Only one earbud (the primary) provides the OHACP service at a time; the secondary neither advertises it nor accepts OHACP connections.
- Both earbuds MUST use the same BLE identity address (or resolvable private addresses made with the same IRK), the same BLE bonding keys and the same GATT table, handles included. Otherwise phones see two devices and do not reconnect by themselves after a role switch.
- At a role switch the device MUST drop the client's link: sessions are not moved between the earbuds. The client reconnects as in 5.8, and a recording in progress goes on as described there under "Earbud role switch".
- The following MUST be synchronised between the earbuds: bindings (6.3), the capture policy (5.9), noise control settings (3.10), the recording notice switch (5.11) and the state of a recording in progress (5.8). Binding keys MUST only travel over an encrypted link between the earbuds.
- A device that cannot meet all of the above MUST use a different `device_id` per earbud; the earbuds are then handled as two devices.

## 2.3 Info characteristic

The value is 16 bytes (fits one read at ATT MTU 23):

| Offset | Field | Type | Description |
|---|---|---|---|
| 0 | `proto_major` | u8 | Highest protocol major version supported by the device |
| 1 | `proto_minor` | u8 | Minor version within that major version |
| 2 | `flags` | u8 | bit 0 `DEV_MODE`: development firmware, may skip physical confirmation and audio encryption (production firmware MUST NOT set it); bit 1 `COC`: L2CAP CoC supported; other bits reserved |
| 3 | `component` | u8 | 0 single device, 1 left earbud, 2 right earbud, 3 charging case; other values reserved |
| 4 | `rx_max_msg` | u16 | Largest message (after reassembly) the device accepts; MUST be ≥ 64 |
| 6 | `coc_psm` | u16 | L2CAP CoC PSM; 0 if not supported |
| 8 | `device_id` | bytes[8] | Stable random identifier of the logical device, generated at manufacture or first boot; MAY be regenerated on factory reset |

Clients MUST ignore bytes beyond the first 16 (reserved for future versions).

## 2.4 Link packets

Every value written to `RX`, every value notified on `TX` and every CoC SDU is one **link packet**:

```
bit:   7   6   5 4    3 2 1 0
     +---+---+------+----------+-----------------
     | S | E |  CH  | LSEQ/TAG | fragment data ...
     +---+---+------+----------+-----------------
```

| Bits | Field | Description |
|---|---|---|
| 7 | `S` | This packet is the first fragment of a message |
| 6 | `E` | This packet is the last fragment of a message |
| 5–4 | `CH` | Logical channel (2.5) |
| 3–0 | `LSEQ` / `TAG` | Device → client: `LSEQ`, link packet counter, +1 per link packet, modulo 16. Client → device: `TAG`, sender tag (below) |

- A message that fits in one packet has `S=E=1`; otherwise the packets are `S=1,E=0`, zero or more `S=0,E=0`, then `S=0,E=1`.
- A link packet MUST NOT exceed the current usable ATT length (`ATT_MTU − 3`) and carries at least 1 byte of fragment data.
- Fragments of different channels may interleave; fragments from one sender on one channel MUST be contiguous and in order, with at most one unfinished message at a time (senders in the client direction are distinguished by `TAG`).
- The receiver reassembles per channel; a reassembled message longer than its own maximum message length is discarded.
- **`LSEQ` discontinuity** (a lost packet, which can only happen in abnormal cases such as a buffer overflow on the phone): the client MUST discard all unfinished messages on all channels and continue with the following packets. Lost audio is detected by frame sequence numbers (4.5); control requests are covered by timeouts (3.7).
- **`TAG`**: several apps on one phone share one link, so their fragments written to `RX` may interleave. Each client picks a random `TAG` from 1–15 after connecting and uses it in all its link packets (0 is reserved). The device reassembles per (channel, `TAG`) and keeps at least 2 unfinished messages at a time, discarding the oldest beyond that. If two apps happen to pick the same tag and send multi-fragment messages at the same time, the messages are corrupted and discarded (or fail authentication); the client retries with a new tag after the timeout. Client writes use Write Request and cannot be lost, so this direction needs no counter.
- The link packet has no checksum: the BLE link layer already applies CRC and retransmission to every air packet; integrity of flash storage is the device implementation's responsibility.

## 2.5 Logical channels

| `CH` | Name | Direction | Content | Send priority |
|---|---|---|---|---|
| 0 | Control | Both | Requests, responses, events (chapter 3) | Highest |
| 1 | Live | Device → client | Live audio messages (4.6) | Medium |
| 2 | Bulk | Device → client | Catch-up audio messages (5.6) | Lowest |
| 3 | Reserved | — | Receivers MUST discard it in 1.0 | — |

In 1.0 clients send only on channel 0.

**Message order**: the device completes the last fragment of each message in sending order; the client processes messages in the order their last fragment arrives. The device MUST finish sending a `SEGMENT_STARTED` event (channel 0) before sending any audio message of that segment.

## 2.6 Flow control and priority

**Device → client:**

- The device runs a send scheduler that takes messages by channel priority: Control > Live > Bulk.
- OHACP sending on the device MUST be non-blocking: when the BLE stack cannot accept data, messages stay in the OHACP queue; when the queue exceeds a threshold, the device downgrades as in 4.9 or drops the oldest live frames and sends a gap.
- The device MUST NOT let OHACP traffic affect the call (eSCO) or the TWS link; it lowers its send rate when needed.

**Client → device:**

- Link packets of control messages MUST use **Write Request** (write with response) so the device can apply back-pressure.
- The number of outstanding requests MUST NOT exceed `max_outstanding` from the HELLO response (at least 1).
- Write Without Response is reserved in 1.0 for a future audio return channel.

## 2.7 L2CAP CoC (optional)

- When `Info.flags.COC=1`, the client MAY open an LE credit-based L2CAP channel on `Info.coc_psm` after HELLO.
- Each CoC SDU is one link packet with exactly the format of 2.4; `LSEQ` counts independently on CoC.
- While CoC is open the device sends channel 1 and 2 messages over CoC; channel 0 stays on GATT. When CoC closes, sending returns to GATT and unfinished messages are discarded.
- Whether CoC improves throughput depends on the platform and MUST be measured.

## 2.8 BLE parameter guidance (informative)

| Parameter | Recommendation | Reason |
|---|---|---|
| ATT MTU | ≥ 247, with DLE (LL payload 251) | See 2.9: too many packets at MTU 23 |
| PHY | 2M where supported | Shorter airtime leaves slots for eSCO and TWS |
| Connection interval (streaming) | 15 ms or 30 ms | 15 ms is the minimum iOS allows and must be a multiple of 15 ms; the HFP eSCO interval is usually 7.5 ms, and integer multiples reduce collisions |
| Connection interval (idle) | ≥ 60 ms, optionally with peripheral latency | Power saving |
| Supervision timeout | 2–6 s | Range required by iOS |

Connection parameters can only be requested by the device with an L2CAP Connection Parameter Update Request; the phone may reject them (iOS apps cannot change them).

## 2.9 Throughput budget (calculated)

ATT payload throughput and link packet rate (rounded up) needed for each configuration. Method: each live message packs n frames, where n is the smallest of "frames within 100 ms", 16 and "message at most 1024 bytes", and at least 1; message length = 3 + n × frame length; the message is split into fragments of `ATT_MTU − 4` bytes, each link packet adding a 1-byte header; dual-track counts twice. Clients use this method to compute the throughput a configuration needs and compare it with `LINK_BUDGET` (3.5) (4.9).

| Configuration | Codec net kbps | ATT MTU 23: kbps / packets per s | ATT MTU 247: kbps / packets per s |
|---|---|---|---|
| mSBC dual-track | 121.6 | 128.7 / 821 | 122.7 / 83 |
| CVSD dual-track | 128.0 | 135.4 / 862 | 129.1 / 83 |
| IMA ADPCM 16 kHz dual-track | 131.2 | 138.7 / 880 | 132.3 / 80 |
| IMA ADPCM 16 kHz mix | 65.6 | 69.4 / 440 | 66.2 / 40 |
| IMA ADPCM 8 kHz dual-track | 67.2 | 71.4 / 460 | 68.0 / 40 |
| IMA ADPCM 8 kHz mix | 33.6 | 35.7 / 230 | 34.0 / 20 |
| Opus 16 kbps dual-track | 32.0 | 35.0 / 220 | 33.4 / 20 |
| Opus 12 kbps dual-track | 24.0 | 26.7 / 180 | 25.4 / 20 |
| Speex 16 kHz 16.8 kbps dual-track | 33.6 | 36.8 / 240 | 35.0 / 20 |
| Speex 8 kHz 8 kbps dual-track | 16.0 | 18.2 / 120 | 17.4 / 20 |

Interpretation:

- iOS commonly sends 4–5 packets per connection event (community reports), about 270–330 packets per second at a 15 ms interval. **At MTU 23** only configurations below about 35 kbps are feasible by packet count (8 kHz ADPCM mix, Opus dual-track, Speex 8 kHz dual-track).
- **At MTU 247** every configuration needs at most about 83 packets per second; the limit becomes free radio time during a call, which MUST be measured on each chip (method: test T1 in `docs/m0/` of the repository).
- Devices SHOULD therefore support MTU ≥ 247 and DLE; devices limited to MTU 23 can only declare low-bitrate configurations.
