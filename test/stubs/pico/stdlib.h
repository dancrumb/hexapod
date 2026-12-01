// Host-side stand-in for the Pico SDK's pico/stdlib.h.
// Provides just enough for the unit tests to build and run on a PC.
#ifndef HOST_STUB_PICO_STDLIB_H
#define HOST_STUB_PICO_STDLIB_H

// Deliberately does not include <math.h>/<stdlib.h>: sources must include
// what they use, or they will compile here but fail in the Pico build.
#include <stdbool.h>
#include <stdint.h>

// A failed hard_assert() fails the current cmocka test (and only that test)
// instead of aborting the program. Tests can check for one deliberately with
// expect_assert_failure(...).
void mock_assert(const int result, const char *const expression,
                 const char *const file, const int line);
#define hard_assert(x) mock_assert((int)(x), #x, __FILE__, __LINE__)

#endif
