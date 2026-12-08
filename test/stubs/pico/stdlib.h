// Host-side stand-in for the Pico SDK's pico/stdlib.h.
// Provides just enough for the unit tests to build and run on a PC.
#ifndef HOST_STUB_PICO_STDLIB_H
#define HOST_STUB_PICO_STDLIB_H

#include <stdbool.h>
#include <stdint.h>
// Must come before cmocka.h, which redefines malloc/free (see below).
#include <stdlib.h>

// The tests are built with UNIT_TESTING and ALLOCATION_TESTING defined, so
// cmocka.h replaces
// malloc/calloc/realloc/free with versions that track allocations. Any memory
// the code under test allocates and doesn't free fails the test.
#include <cmocka.h>

// A failed hard_assert() fails the current cmocka test (and only that test)
// instead of aborting the program. Tests can check for one deliberately with
// expect_assert_failure(...).
#define hard_assert(x) mock_assert((int)(x), #x, __FILE__, __LINE__)

// The SDK's name for unsigned int
typedef unsigned int uint;

// On the Pico this puts a function in RAM; the host has nothing to do.
#define __not_in_flash_func(func_name) func_name

#endif
