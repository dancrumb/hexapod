// Host-side stand-in for the Pico SDK's hardware/gpio.h.
// Provides just enough for the unit tests to build and run on a PC.
#ifndef HOST_STUB_HARDWARE_GPIO_H
#define HOST_STUB_HARDWARE_GPIO_H

#include <stdbool.h>

// Writes to a pin are discarded on the host.
static inline void gpio_put(unsigned int gpio, bool value)
{
    (void)gpio;
    (void)value;
}

#endif
