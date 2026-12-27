// Host-side stand-in for the Pico SDK's hardware/adc.h.
// Provides just enough for the unit tests to build and run on a PC.
#ifndef HOST_STUB_HARDWARE_ADC_H
#define HOST_STUB_HARDWARE_ADC_H

#include <stdbool.h>
#include <stdint.h>

// As on the RP2350A, where inputs 0 to 3 are GPIOs 26 to 29
#define ADC_BASE_PIN 26
#define HOST_ADC_INPUT_COUNT 4

typedef struct HostAdc
{
    bool initialised;
    unsigned int selected;
    // Whether adc_gpio_init() has been called for each input's pin
    bool pinReady[HOST_ADC_INPUT_COUNT];
    // What each input reads, for tests to set
    uint16_t readings[HOST_ADC_INPUT_COUNT];
    // How many times any input has been read
    unsigned int reads;
} HostAdc;

// Defined in stubs/pico_host.c
extern HostAdc host_adc;

static inline void adc_init(void)
{
    host_adc.initialised = true;
}

static inline void adc_gpio_init(unsigned int gpio)
{
    host_adc.pinReady[gpio - ADC_BASE_PIN] = true;
}

static inline void adc_select_input(unsigned int input)
{
    host_adc.selected = input;
}

static inline uint16_t adc_read(void)
{
    host_adc.reads++;
    return host_adc.readings[host_adc.selected];
}

#endif
