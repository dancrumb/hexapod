// Host-side stand-in for the Pico SDK's pico/time.h.
// Provides just enough for the unit tests to build and run on a PC.
#ifndef HOST_STUB_PICO_TIME_H
#define HOST_STUB_PICO_TIME_H

#include <stdint.h>

// Microseconds since boot, as in the SDK's (non-opaque) absolute_time_t.
typedef uint64_t absolute_time_t;

// The clock is frozen at 0 on the host.
static inline absolute_time_t get_absolute_time(void)
{
    return 0;
}

// Microseconds from `from` to `to`; negative if `to` is earlier.
static inline int64_t absolute_time_diff_us(absolute_time_t from, absolute_time_t to)
{
    return (int64_t)(to - from);
}

#endif
