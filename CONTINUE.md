# CONTINUE — fast_bus pick-up doc

Read first on any session resume. Companion to `README.md` (architecture +
construction plan) and `docs/protocol.md` (wire spec).

## Current focus (decided 2026-06-05)

**Develop the Raspberry Pi Pico 2 dongle FIRST.**

The first shippable deliverable is the **bus controller running as a USB-CDC
dongle** — the message-control role on core0 — not the full peer fabric. Build
it in this order, then stop and bench it before adding the rest:

1. **PIO PHY** (`port/rp2350/phy_pio_rs485.c`) — 9-bit TX/RX state machines, DE
   side-set, RX DMA→ring, self-echo discard. **Gating task.** Verify DI→RO
   loopback first, then a transceiver.
2. **Vendor the full s_engine** into `engine/` (static fn-index dispatch) and
   stand up the **message-control chain** on core0, calling the `bus_*` builtins.
3. **USB-CDC uplink** (`port/rp2350/uplink_usb_cdc.c`) — port the motioncore
   libcomm host frame so a Linux/Pi host registers the roster and round-trips a
   message. **This completes the dongle.**

Deferred until the dongle is green: the **application chain on core1**, the
**FreeRTOS-queue seam** between the two engine instances, **peer node→node**
messaging, and **reliable-DATA** ack tracking.

## State at last commit

- Chip-independent `core/` is real and host-tested (`make -C tools test`).
- `port/rp2350/` PHY + uplink are skeletons with the design captured in comments.
- Engine is **not vendored yet** — that is the next code step (Step 2 above).

## Build reminders

```sh
make -C tools test                                   # host codec self-test
export PICO_SDK_PATH=...  FREERTOS_KERNEL_PATH=...    # RPi FreeRTOS fork
cmake -B build -G Ninja && cmake --build build        # bus_controller.uf2 / slave.uf2
```

Cross toolchain is on the Pi dev host (`ssh robot`), not WSL — same as
motioncore `firmware/pico`.
