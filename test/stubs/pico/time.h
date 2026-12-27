// Host-side stand-in for the Pico SDK's pico/time.h.
// Provides just enough for the unit tests to build and run on a PC.
#ifndef HOST_STUB_PICO_TIME_H
#define HOST_STUB_PICO_TIME_H

#include <stdint.h>

// Microseconds since boot, as in the SDK's (non-opaque) absolute_time_t.
typedef uint64_t absolute_time_t;

// The host clock only moves when a test sets it (defined in stubs/pico_host.c).
// It starts at 0.
extern absolute_time_t host_time_us;

static inline absolute_time_t get_absolute_time(void)
{
    return host_time_us;
}

static inline absolute_time_t from_us_since_boot(uint64_t us)
{
    return us;
}

static inline uint64_t to_us_since_boot(absolute_time_t t)
{
    return t;
}

static inline absolute_time_t delayed_by_us(const absolute_time_t t, uint64_t us)
{
    return t + us;
}

// Microseconds from `from` to `to`; negative if `to` is earlier.
static inline int64_t absolute_time_diff_us(absolute_time_t from, absolute_time_t to)
{
    return (int64_t)(to - from);
}

#endif
