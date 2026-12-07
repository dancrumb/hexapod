// State behind the host stubs for the Pico SDK, shared by the code under
// test and the tests. Linked into every host test.
#include "pico/time.h"
#include "hardware/gpio.h"

absolute_time_t host_time_us = 0;

HostGpio host_gpio[HOST_GPIO_COUNT];
