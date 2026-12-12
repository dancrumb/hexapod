#include "shift_register.h"

#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/pio.h"

#include "pins.h"
#include "shift_register.pio.h"

// The program side-sets SRCLK and RCLK together, so they must be adjacent
_Static_assert(SR_RCLK == SR_CLOCK + 1, "SR_RCLK must be the GPIO after SR_CLOCK");

static PIO pio;
static uint sm;
static uint offset;

void shiftRegisterInit(void)
{
    // Outputs off until there's a known frame in the registers. gpio_put()
    // before gpio_set_dir() so the pin never drives low.
    gpio_init(SR_OE_BAR);
    gpio_put(SR_OE_BAR, 1);
    gpio_set_dir(SR_OE_BAR, GPIO_OUT);

    const uint lowPin = SR_DATA < SR_CLOCK ? SR_DATA : SR_CLOCK;
    const uint highPin = SR_DATA > SR_RCLK ? SR_DATA : SR_RCLK;
    const bool claimed = pio_claim_free_sm_and_add_program_for_gpio_range(
        &shift_register_program, &pio, &sm, &offset, lowPin, highPin - lowPin + 1, true);
    hard_assert(claimed);

    shift_register_program_init(pio, sm, offset, SR_DATA, SR_CLOCK, SHIFT_REGISTER_CLOCK_HZ);

    shiftRegisterWrite(0);
    shiftRegisterFlush();
}

/**
 * The OSR shifts out MSB first from bit 31, so the frame goes in the top 24
 * bits, with Q23's bit sent first so that it ends up at the end of the chain
 */
static inline uint32_t toFifoWord(uint32_t bits)
{
    return bits << (32 - SHIFT_REGISTER_BITS);
}

// Called from the servo pulse alarm, which runs from RAM
void __not_in_flash_func(shiftRegisterWrite)(uint32_t bits)
{
    pio_sm_put_blocking(pio, sm, toFifoWord(bits));
}

bool shiftRegisterTryWrite(uint32_t bits)
{
    if (pio_sm_is_tx_fifo_full(pio, sm))
    {
        return false;
    }
    pio_sm_put(pio, sm, toFifoWord(bits));
    return true;
}

void shiftRegisterFlush(void)
{
    // The SM only stalls on an empty TX FIFO at the first OUT of a frame,
    // which is after the previous frame's latch. TXSTALL is sticky and set
    // on every stalled cycle, so clearing it once the FIFO is empty and
    // waiting for it again means the last frame is out.
    const uint32_t stalled = 1u << (PIO_FDEBUG_TXSTALL_LSB + sm);

    while (!pio_sm_is_tx_fifo_empty(pio, sm))
    {
        tight_loop_contents();
    }
    pio->fdebug = stalled;
    while (!(pio->fdebug & stalled))
    {
        tight_loop_contents();
    }
}

void shiftRegisterOutputEnable(bool enable)
{
    gpio_put(SR_OE_BAR, !enable);
}
