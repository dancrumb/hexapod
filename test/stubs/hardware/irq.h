// Host-side stand-in for the Pico SDK's hardware/irq.h.
// Provides just enough for the unit tests to build and run on a PC.
#ifndef HOST_STUB_HARDWARE_IRQ_H
#define HOST_STUB_HARDWARE_IRQ_H

#include <stdint.h>

#define PICO_HIGHEST_IRQ_PRIORITY 0x00

// The host has no interrupts, so priorities do nothing.
static inline void irq_set_priority(unsigned int num, uint8_t hardware_priority)
{
    (void)num;
    (void)hardware_priority;
}

#endif
