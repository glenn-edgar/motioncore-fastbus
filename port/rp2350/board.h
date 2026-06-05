// ============================================================================
// board.h — RP2350 / Pico 2 W board glue shared by the port layer.
//
// Pin map (provisional — confirm against the carrier when the transceiver
// board is wired):
//   RS-485 via PIO:
//     GP0  = DI  (PIO TX -> transceiver driver input)
//     GP1  = RO  (transceiver receiver output -> PIO RX)
//     GP2  = DE/RE (direction, driven by PIO side-set; tie /RE to DE)
//   Uplink: USB-CDC (native USB).
// ============================================================================
#pragma once

#include <stdint.h>

#define BUS_PIN_DI   0u   // PIO TX out
#define BUS_PIN_RO   1u   // PIO RX in
#define BUS_PIN_DE   2u   // direction, PIO side-set

#define BUS_DEFAULT_BAUD  400000u

uint32_t board_millis(void);   // ms since boot (used by the scheduler)
void     board_init(void);
