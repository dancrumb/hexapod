// Host-side stand-in for shift_register/shift_register.c, which needs the
// PIO. Records what the code under test does to the shift registers, for
// tests to check (defined in stubs/shift_register_host.c, linked into the
// tests that need it).
#ifndef HOST_STUB_SHIFT_REGISTER_H
#define HOST_STUB_SHIFT_REGISTER_H

#include <stdbool.h>
#include <stdint.h>

#include "shift_register/shift_register.h"

typedef struct HostShiftRegister
{
    bool initialised;
    bool outputEnabled;
    /**
     * The last frame written: what Q0..Q23 show once it's latched
     */
    uint32_t frame;
    /**
     * How many frames have been written
     */
    unsigned int writes;
} HostShiftRegister;

extern HostShiftRegister host_shift_register;

#endif
