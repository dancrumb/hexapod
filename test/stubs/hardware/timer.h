// Host-side stand-in for the Pico SDK's hardware/timer.h.
// Provides just enough for the unit tests to build and run on a PC.
//
// There is one hardware alarm, number 0. Nothing fires it: a test does, by
// moving the host clock to host_alarm_target and calling host_alarm_callback.
#ifndef HOST_STUB_HARDWARE_TIMER_H
#define HOST_STUB_HARDWARE_TIMER_H

#include <stdbool.h>
#include <stdint.h>

#include "pico/time.h"

typedef void (*hardware_alarm_callback_t)(unsigned int alarm_num);

// The alarm's state, for tests to check (defined in stubs/pico_host.c).
extern bool host_alarm_claimed;
extern hardware_alarm_callback_t host_alarm_callback;
extern bool host_alarm_armed;
extern absolute_time_t host_alarm_target;

static inline uint64_t time_us_64(void)
{
    return host_time_us;
}

static inline int hardware_alarm_claim_unused(bool required)
{
    (void)required;
    host_alarm_claimed = true;
    return 0;
}

static inline void hardware_alarm_unclaim(unsigned int alarm_num)
{
    (void)alarm_num;
    host_alarm_claimed = false;
}

static inline unsigned int hardware_alarm_get_irq_num(unsigned int alarm_num)
{
    return alarm_num;
}

static inline void hardware_alarm_set_callback(unsigned int alarm_num, hardware_alarm_callback_t callback)
{
    (void)alarm_num;
    host_alarm_callback = callback;
}

// As on the Pico, a target that isn't in the future is "missed": the alarm
// isn't armed and this returns true.
static inline bool hardware_alarm_set_target(unsigned int alarm_num, absolute_time_t t)
{
    (void)alarm_num;
    if (t <= host_time_us)
    {
        host_alarm_armed = false;
        return true;
    }
    host_alarm_target = t;
    host_alarm_armed = true;
    return false;
}

static inline void hardware_alarm_cancel(unsigned int alarm_num)
{
    (void)alarm_num;
    host_alarm_armed = false;
}

#endif
