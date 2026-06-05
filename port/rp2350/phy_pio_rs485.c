// ============================================================================
// phy_pio_rs485.c — RP2350 PIO implementation of bus_phy.h (the 9-bit RS-485 PHY).
//
// STATUS: SKELETON. Implements the bus_phy.h contract so the firmware links and
// the protocol core can be exercised; the PIO programs and DMA wiring are the
// first bench task. Design captured below so bring-up is execution, not design.
//
// Why PIO (not the PL011 UART): the RP2350 hardware UART is 8-bit only and has
// no 9-bit/MPCM mode, so it cannot carry the address-marker bit this bus needs.
// A PIO state machine clocks out true 9-bit symbols and (via side-set) drives
// DE/RE with bit-accurate timing — exactly the SERCOM 9-bit role on the SAMD21,
// now at the 400 kbaud target with cycles to spare.
//
// Planned implementation
// ----------------------
// TX SM (9-bit, side-set DE):
//   * autopull 32, pull a right-justified 9-bit symbol from the TX FIFO.
//   * side-set pin = DE: assert before the start bit of the first symbol of a
//     burst, hold through the burst, release one bit-time after the last stop
//     bit. (A small wrapper or the CPU sequences DE around a multi-symbol burst;
//     simplest: CPU raises DE, pushes all words, waits for FIFO+SM idle, drops DE.)
//   * frame = 1 start (0) + 9 data (LSB first) + 1 stop (1) at the bit clock.
//   * fed by a TX DMA channel from the encoded word array (bus_frame_encode).
//
// RX SM (9-bit):
//   * detect start bit, sample 9 data bits at mid-bit, push a right-justified
//     9-bit word (bit8 = address marker) to the RX FIFO.
//   * RX DMA (or the FIFO IRQ) lands words in s_rx_ring; bus_phy_rx_pop drains it.
//   * shared-bus self-echo: while DE is asserted the node hears its own TX. Arm a
//     skip counter (= words being sent) the way reference/samd21/samd21_rs485.c
//     does, and discard that many RX words. Alternatively gate the RX SM off
//     while DE is high — decide on the bench (gating is cleaner if timing allows).
//
// Clocking: SM clkdiv set from sys_clk so the bit clock = baud. At 400 kbaud and
// 150 MHz sys_clk the divisor has ample resolution.
// ============================================================================
#include "bus_phy.h"
#include "board.h"
#include "pico/stdlib.h"

#define RX_RING_LEN   512u            // M33 has RAM; hold several frames + echo
#define RX_RING_MASK  (RX_RING_LEN - 1u)

static volatile uint16_t s_rx_ring[RX_RING_LEN];
static volatile uint16_t s_rx_head, s_rx_tail;
static volatile uint32_t s_rx_overrun, s_rx_words;
static uint32_t          s_baud = BUS_DEFAULT_BAUD;

void bus_phy_init(uint32_t baud) {
    if (baud) s_baud = baud;
    s_rx_head = s_rx_tail = 0;
    s_rx_overrun = s_rx_words = 0;
    // TODO(bring-up): claim PIO + 2 SMs, load 9-bit TX/RX programs, init GPIOs
    //   (BUS_PIN_DI/RO/DE), set clkdiv for s_baud, wire RX DMA/IRQ -> s_rx_ring.
}

void bus_phy_set_baud(uint32_t baud) {
    if (!baud) return;
    s_baud = baud;
    // TODO(bring-up): recompute and apply both SM clkdivs.
}

bool bus_phy_send_words(const uint16_t *words, uint16_t n) {
    if (!words || n == 0) return false;
    // TODO(bring-up): assert DE; push n right-justified 9-bit words to the TX
    //   FIFO (or kick a TX DMA); wait for SM idle (last stop bit shifted);
    //   release DE; account for/discard self-echo. Blocking is fine for the BC
    //   slot loop; the node window can reuse the same call.
    (void)words; (void)n;
    return true;
}

bool bus_phy_tx_busy(void) {
    return false;   // blocking send for now
}

bool bus_phy_rx_pop(uint16_t *word9) {
    if (s_rx_tail == s_rx_head) return false;
    *word9 = s_rx_ring[s_rx_tail];
    s_rx_tail = (uint16_t)((s_rx_tail + 1u) & RX_RING_MASK);
    return true;
}

void bus_phy_rx_flush(void) {
    s_rx_tail = s_rx_head;
}

uint32_t bus_phy_rx_overrun(void) { return s_rx_overrun; }
uint32_t bus_phy_rx_words(void)   { return s_rx_words; }

// Helper the RX DMA/IRQ path will call to land a received word (here so the ring
// discipline lives in one place). Unused until the PIO RX path is wired.
void phy_rx_push(uint16_t word9) {
    uint16_t next = (uint16_t)((s_rx_head + 1u) & RX_RING_MASK);
    if (next == s_rx_tail) { s_rx_overrun++; return; }
    s_rx_ring[s_rx_head] = word9;
    s_rx_head = next;
    s_rx_words++;
}
