# motioncore-fastbus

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

See [`docs/protocol.md`](docs/protocol.md) for the wire spec and rationale.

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
- **Full chain-tree engine, two instances.** The SAMD21 ran the *stripped*
  s_engine M-port because of its 32 KB SRAM. The RP2350's ~520 KB lets the
  controller run the **full C s_engine** (static fn-index dispatch, so the two
  instances stay isolated) across both M33 cores:
  - **core0** — a *message-control* chain: the bus arbiter + USB-dongle/message
    routing, driving the `bus_*` builtins.
  - **core1** — the *application* chain that runs on the chip.
  - The two engines exchange work over a FreeRTOS queue.
- **Lean otherwise.** No four-layer commissioning / interlock DSL carried over —
  the SAMD21 BC was stripped on purpose and we keep the surface small.

The portable C core below is the **mechanism** (framing, arbitration, roster, the
PHY); the chains are the **policy** that drives it via `io_call` builtins.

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
  bus_controller/  ROLE=bus_controller — core0 message-control / core1 application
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

## Construction plan

The core compiles and the codec is host-verified. The remaining work is staged
risk-first — the two-instance engine and the PIO PHY are independent foundations,
so they run in parallel; everything else depends on them.

| # | Step | Verify |
|---|------|--------|
| 1 | Vendor the full s_engine; two isolated instances, one per core (static dispatch) | core0/core1 each tick their own chain |
| 2 | Expose the C core as `bus_*` engine builtins (`io_call`) | host-test builtins against the codec |
| 3 | **PIO PHY** — 9-bit TX/RX SMs, DE side-set, RX DMA→ring, self-echo (*gating*) | DI→RO loopback, then a transceiver |
| 4 | Message-control chain — round-robin grant, two-node POLL→NO_MESSAGE, DEAD detect | BC + 1 node liveness |
| 5 | USB-CDC uplink + libcomm host frame | a host registers the roster + round-trips a message |
| 6 | Application chain on core1 + the FreeRTOS-queue seam | app chain emits a frame onto the bus |
| 7 | Peer node→node DATA, reliable-DATA ack-table, bus-progress watchdog | node J gets node K's frame; BC only grants |

## License

[MIT](LICENSE) © 2026 Glenn Edgar
