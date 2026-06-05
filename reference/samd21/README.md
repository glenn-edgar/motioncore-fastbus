# reference/samd21 — the starting point (read-only)

Verbatim copies of the motioncore SAMD21 `register_dongle` (ROLE=bus_controller)
source that fast_bus started from. **Not built** — kept for reference while the
RP2350 port is written. Do not edit; port logic into `core/` and `port/rp2350/`.

| File | What it seeds in fast_bus |
|---|---|
| `samd21_rs485.c/.h` | 9-bit MPCM driver + frame assembler → `core/bus_frame.*` (portable) + `port/rp2350/phy_pio_rs485.c` (PIO PHY) |
| `bus_roster.c/.h` | RAM-only roster → `core/bus_roster.*` (widened to 128 nodes, peer flag) |
| `frame.c/.h` | libcomm CRC-8/AUTOSAR → `core/bus_crc8.*` |
| `rs485-bus-protocol-bc2-bc3.md` | BC-2/BC-3 wire spec → `docs/protocol.md` (generalized to the peer fabric) |

Origin: `motioncore-prototype/samd21/apps/register_dongle/` @ main (2026-06-05).
