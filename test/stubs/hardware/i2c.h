// Host-side stand-in for the Pico SDK's hardware/i2c.h.
// Provides just enough for the unit tests to build and run on a PC.
//
// I2C1 has a fake 24LC02B EEPROM on it (defined in stubs/i2c_host.c), which
// tests can inspect and change through host_eeprom.
#ifndef HOST_STUB_HARDWARE_I2C_H
#define HOST_STUB_HARDWARE_I2C_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pico/time.h"

// What the SDK returns when the device doesn't acknowledge
#define PICO_ERROR_GENERIC -1

typedef struct i2c_inst
{
    unsigned int baudrate;
} i2c_inst_t;

extern i2c_inst_t i2c1_inst;
#define i2c1 (&i2c1_inst)

// Each byte on the bus, the address byte included, moves the host clock on
// by this much, so a driver that waits on the clock sees time pass.
#define HOST_I2C_BYTE_US 25

typedef struct HostEeprom
{
    // Whether the chip answers at all
    bool present;
    uint8_t address;
    uint8_t memory[256];
    // Where the next read starts, or where the last write set it
    uint8_t counter;
    // How long a page write keeps the chip busy
    uint64_t writeCycleUs;
    // While the clock is before this, the chip is storing a page and
    // doesn't acknowledge its address
    absolute_time_t busyUntil;
    // Page writes the chip has accepted
    unsigned int pageWrites;
} HostEeprom;

extern HostEeprom host_eeprom;

unsigned int i2c_init(i2c_inst_t *i2c, unsigned int baudrate);

// The timeouts are ignored: the fake chip never holds the bus.
int i2c_write_timeout_us(i2c_inst_t *i2c, uint8_t addr, const uint8_t *src, size_t len, bool nostop,
                         unsigned int timeout_us);
int i2c_read_timeout_us(i2c_inst_t *i2c, uint8_t addr, uint8_t *dst, size_t len, bool nostop,
                        unsigned int timeout_us);

#endif
