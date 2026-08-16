# LZD-Isaiah AI Companion Protocol v1

The implementation in `src/main/ai/` is the normative reference. This document is an integration overview for protocol revision `PHASE1A_FINAL`.

## Transport

- UART4, 1,000,000 baud, RX/TX, non-inverted
- COBS-framed packets terminated by `0x00`
- Magic `0x5A4C`, protocol version `1`, CRC32C
- Little-endian integer and IEEE-754 float payload fields

## Messages

| ID | Direction | Message | Rate / condition |
| --- | --- | --- | --- |
| `0x01` | Companion → FC | Heartbeat | Must remain newer than 300 ms |
| `0x02` | Companion → FC | CTBR command | 50 Hz nominal; must remain newer than 100 ms |
| `0x81` | FC → Companion | H7 status | 20 Hz |
| `0x82` | FC → Companion | IMU sample | 250 Hz nominal |

## Control authority

AI control is permitted only while the craft is armed, RC is healthy, USER2 is active, native failsafe is inactive, heartbeat and CTBR streams are current, all companion health bits are set, and no safety fault is latched. Invalid or stale input revokes companion authority. Disarming resets the latched companion fault state.

## Command envelope

- Collective: `0.0 … 0.65`
- Roll rate `p`: `-1.0 … +1.0 rad/s`
- Pitch rate `q`: `-1.0 … +1.0 rad/s`
- Yaw rate `r`: `-0.8 … +0.8 rad/s`
- Nominal period: 20 ms

Three consecutive clamped commands latch an invalid-command failure. Implementers should inspect `ai_protocol.h`, `ai_protocol.c`, and `ai_safety.c` before integrating; field offsets and validation rules in source take precedence over this summary.

