#ifndef SHIFT_REGISTER_H
#define SHIFT_REGISTER_H

#include <stdbool.h>
#include <stdint.h>

/**
 * Three chained 74HCT595s, driven by a PIO state machine through the SR_*
 * pins. Bit n of a frame appears on output Qn (Q0..Q7 on the first register
 * in the chain, Q16..Q23 on the last).
 *
 * Frames are queued in the PIO's TX FIFO (8 deep) and each is clocked in and
 * latched as a whole, so the outputs never show a half-shifted frame.
 */

#define SHIFT_REGISTER_BITS 24u

/**
 * SRCLK rate. A frame takes 50 PIO cycles (25 SRCLK periods): 6.25 µs at
 * 4 MHz. 74HCT595s manage at least 20 MHz at 5 V; keep this lower
 * for long wires.
 */
#define SHIFT_REGISTER_CLOCK_HZ 4000000u

/**
 * How long a frame takes to clock in and latch, in whole µs, rounded up:
 * SHIFT_REGISTER_BITS + 1 SRCLK periods (see shift_register.pio)
 */
#define SHIFT_REGISTER_FRAME_uS \
    (((SHIFT_REGISTER_BITS + 1u) * 1000000u + SHIFT_REGISTER_CLOCK_HZ - 1u) / SHIFT_REGISTER_CLOCK_HZ)

/**
 * Claims a PIO state machine and starts it, clears all 24 outputs and waits
 * until that frame is latched. The outputs are left disabled (SR_OE_BAR
 * high): call shiftRegisterOutputEnable(true) to drive them.
 */
void shiftRegisterInit(void);

/**
 * Queues a frame: the low 24 bits of bits, bit n going to Qn. Waits if the
 * FIFO is full.
 */
void shiftRegisterWrite(uint32_t bits);

/**
 * Queues a frame unless the FIFO is full.
 *
 * @returns true if the frame was queued
 */
bool shiftRegisterTryWrite(uint32_t bits);

/**
 * Waits until every queued frame is latched onto the outputs
 */
void shiftRegisterFlush(void);

/**
 * Drives SR_OE_BAR: true lets the registers drive Q0..Q23, false puts them
 * in high impedance.
 */
void shiftRegisterOutputEnable(bool enable);

#endif
