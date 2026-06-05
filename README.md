# fast_bus

A **fast 9-bit RS-485 peer bus** with the bus controller on a **Pico 2 W
(RP2350)**. Nodes are M33-class MCUs with memory (Pico 2 W now; STM32 U5/H5
later); a Nordic M33 (nRF5340) is a possible Thread-bridge controller down the
line.

This is a **standalone repository / build container**, intentionally separate
from the motioncore prototype. It started from the motioncore SAMD21
`bus_controller` firmware (kept in `reference/samd21/` as the labeled starting
point) and was generalized along three axes:

1. **Faster** — 115200 → **400 kbaud** target.
2. **Peer fabric** — nodes message each other directly (one hop) inside a
   BC-granted window, not just master↔slave.
3. **Active controller** — the BC originates and routes traffic, not just bridge
   USB; the host link is one message source among others.

See `docs/protocol.md` for the wire spec and the design rationale.

## Why the design is shaped this way

- **9-bit MPCM kept.** The 9th UART bit marks the address byte ("new message,
  here's the dest") so the RX ISR resyncs and filters cheaply. 128-node space.
- **PIO PHY, not the hardware UART.** The RP2350 PL011 is 8-bit only; PIO clocks
  true 9-bit symbols and drives DE/RE with side-set timing. (STM32 gets this
  natively via USART address-mark mode — an easier future port.)
- **Two portability seams, drawn day one** so future chips are a new directory,
  not a rewrite:
  - `core/bus_phy.h` — southbound 9-bit RS-485 line (`port/rp2350/phy_pio_rs485.c`).
  - `core/bus_uplink.h` — northbound host link (`port/rp2350/uplink_usb_cdc.c`
    now; an OpenThread bridge later for the Nordic BC).
- **Lean core.** No s_engine DSL / four-layer commissioning / interlock DSL — the
  SAMD21 BC was stripped on purpose and we keep it that way.

## Layout

```
core/        chip-independent C — builds on RP2350, STM32, or a host
  bus_addr.h     address space + 9-bit framing + frame-type constants
  bus_crc8.*     CRC-8/AUTOSAR
  bus_frame.*    BC-2 frame codec + reentrant RX assembler   (host-tested)
  bus_roster.*   RAM-only node roster held by the controller
  bus_sched.*    controller arbiter — grant cycle + peer windows   (skeleton)
  bus_node.*     node side — in-window reply + peer send            (skeleton)
  bus_phy.h      southbound PHY seam
  bus_uplink.h   northbound uplink seam
port/rp2350/  PIO RS-485 PHY, USB-CDC uplink, board glue            (skeleton)
app/
  bus_controller/  ROLE=bus_controller — core0 arbiter / core1 uplink
  slave/           ROLE=slave           — node window logic
reference/samd21/  the stripped SAMD21 bus controller — starting point
tools/        host build of the codec self-test (no SDK)
docs/protocol.md
```

## Build

**Host self-test** (no SDK — proves the core is portable):

```sh
make -C tools test     # -> "frame_selftest: all checks passed"
```

**Firmware** (Pico SDK + the Raspberry Pi FreeRTOS-Kernel fork, same toolchain as
`motioncore/firmware/pico`):

```sh
export PICO_SDK_PATH=/path/to/pico-sdk
export FREERTOS_KERNEL_PATH=/path/to/FreeRTOS-Kernel   # RPi fork
cmake -B build -G Ninja
cmake --build build           # -> build/bus_controller.uf2, build/slave.uf2
```

## Bring-up order (what's next)

The core compiles and the codec is host-verified; the hardware-timed pieces are
staged so each step is bench-checkable:

1. **PIO PHY** (`port/rp2350/phy_pio_rs485.c`) — 9-bit TX/RX state machines, DE
   side-set, RX DMA→ring, self-echo discard. Loopback DI→RO first, then a
   transceiver. *This is the gating task.*
2. **Two-node liveness** — BC `POLL` → node `NO_MESSAGE`; fill the
   `bus_sched_tick` / `bus_node_task` window loops; confirm round-robin + DEAD
   detection.
3. **Peer messaging** — node→node `DATA` in-window; BC observes but does not relay.
4. **Reliable DATA** — BC ack-table + node ACK/NAK + retransmit.
5. **USB-CDC uplink** (`uplink_usb_cdc.c`) — port the motioncore libcomm host
   frame so a Linux/Pi host registers the roster and exchanges messages.
6. **Bus-progress watchdog** — pet on byte progress only (see protocol §6).
```
