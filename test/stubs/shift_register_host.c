// Host-side stand-in for shift_register/shift_register.c: every frame is
// latched as soon as it's written.
#include "shift_register_host.h"

#include "pico/stdlib.h"

HostShiftRegister host_shift_register;

void shiftRegisterInit(void)
{
    host_shift_register = (HostShiftRegister){.initialised = true};
}

void shiftRegisterWrite(uint32_t bits)
{
    // As on the Pico, only the low 24 bits reach the outputs
    host_shift_register.frame = bits & ((1u << SHIFT_REGISTER_BITS) - 1);
    host_shift_register.writes++;
}

bool shiftRegisterTryWrite(uint32_t bits)
{
    shiftRegisterWrite(bits);
    return true;
}

void shiftRegisterFlush(void)
{
}

void shiftRegisterOutputEnable(bool enable)
{
    host_shift_register.outputEnabled = enable;
}
