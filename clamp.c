#include <stdint.h>
#include "pico/stdlib.h"
#include "clamp.h"

uint16_t clamp16(const uint16_t min, const uint16_t max, const uint16_t val)
{
    hard_assert(min <= max);
    if (val < min)
    {
        return min;
    }
    if (val > max)
    {
        return max;
    }
    return val;
}

uint8_t clamp8(const uint8_t min, const uint8_t max, const uint8_t val)
{
    hard_assert(min <= max);
    if (val < min)
    {
        return min;
    }
    if (val > max)
    {
        return max;
    }
    return val;
}