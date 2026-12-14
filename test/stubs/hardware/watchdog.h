// Host-side stand-in for the Pico SDK's hardware/watchdog.h.
// Provides just enough for the unit tests to build and run on a PC.
#ifndef HOST_STUB_HARDWARE_WATCHDOG_H
#define HOST_STUB_HARDWARE_WATCHDOG_H

#include <stdint.h>

// The host has nothing to reboot.
static inline void watchdog_reboot(uint32_t pc, uint32_t sp, uint32_t delay_ms)
{
    (void)pc;
    (void)sp;
    (void)delay_ms;
}

#endif
