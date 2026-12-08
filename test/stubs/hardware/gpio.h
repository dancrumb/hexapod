// Host-side stand-in for the Pico SDK's hardware/gpio.h.
// Provides just enough for the unit tests to build and run on a PC.
#ifndef HOST_STUB_HARDWARE_GPIO_H
#define HOST_STUB_HARDWARE_GPIO_H

#include <stdbool.h>
#include <stdint.h>

#define GPIO_IN false
#define GPIO_OUT true

#define HOST_GPIO_COUNT 48

// What the code under test has done to each pin, for tests to check
// (defined in stubs/pico_host.c).
typedef struct HostGpio
{
    bool initialised;
    bool output;
    bool level;
} HostGpio;

extern HostGpio host_gpio[HOST_GPIO_COUNT];

// As on the Pico, gpio_init() leaves the pin an input, driven low.
static inline void gpio_init(unsigned int gpio)
{
    host_gpio[gpio] = (HostGpio){.initialised = true, .output = false, .level = false};
}

static inline void gpio_set_dir(unsigned int gpio, bool out)
{
    host_gpio[gpio].output = out;
}

static inline void gpio_put(unsigned int gpio, bool value)
{
    host_gpio[gpio].level = value;
}

// Sets every pin in the mask high
static inline void gpio_set_mask(uint32_t mask)
{
    for (unsigned int gpio = 0; gpio < 32; gpio++)
    {
        if (mask & (1u << gpio))
        {
            host_gpio[gpio].level = true;
        }
    }
}

// Sets every pin in the mask low
static inline void gpio_clr_mask(uint32_t mask)
{
    for (unsigned int gpio = 0; gpio < 32; gpio++)
    {
        if (mask & (1u << gpio))
        {
            host_gpio[gpio].level = false;
        }
    }
}

#endif
