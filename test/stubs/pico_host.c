// State behind the host stubs for the Pico SDK, shared by the code under
// test and the tests. Linked into every host test.
#include <stddef.h>

#include "pico/time.h"
#include "hardware/adc.h"
#include "hardware/gpio.h"
#include "hardware/timer.h"

absolute_time_t host_time_us = 0;

HostGpio host_gpio[HOST_GPIO_COUNT];

HostAdc host_adc;

bool host_alarm_claimed = false;
hardware_alarm_callback_t host_alarm_callback = NULL;
bool host_alarm_armed = false;
absolute_time_t host_alarm_target = 0;
