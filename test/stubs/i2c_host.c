// A fake 24LC02B EEPROM on I2C1, behind the host stub for hardware/i2c.h.
// It keeps the chip's quirks that a driver has to handle: a page write wraps
// round within its 8-byte page, and the chip ignores its address while it
// stores a page.
#include <stdint.h>
#include <stdlib.h>

#include <cmocka.h>

#include "pico/time.h"
#include "hardware/i2c.h"

#define PAGE_SIZE 8

i2c_inst_t i2c1_inst;

HostEeprom host_eeprom;

unsigned int i2c_init(i2c_inst_t *i2c, unsigned int baudrate)
{
    i2c->baudrate = baudrate;
    return baudrate;
}

// Moves the clock on by the time the transfer takes, and says whether the
// chip acknowledged its address
static bool transfer(i2c_inst_t *i2c, uint8_t addr, size_t len)
{
    assert_ptr_equal(i2c1, i2c);
    // As in the SDK, which can't send zero-length transfers
    assert_true(len > 0);
    host_time_us += (len + 1) * HOST_I2C_BYTE_US;
    return host_eeprom.present && addr == host_eeprom.address && host_time_us >= host_eeprom.busyUntil;
}

int i2c_write_timeout_us(i2c_inst_t *i2c, uint8_t addr, const uint8_t *src, size_t len, bool nostop,
                         unsigned int timeout_us)
{
    (void)timeout_us;
    if (!transfer(i2c, addr, len))
    {
        return PICO_ERROR_GENERIC;
    }

    host_eeprom.counter = src[0];
    if (len > 1)
    {
        // The chip only stores data once the write is stopped
        assert_false(nostop);
        const uint8_t pageStart = host_eeprom.counter & ~(PAGE_SIZE - 1);
        for (size_t i = 1; i < len; i++)
        {
            host_eeprom.memory[pageStart | ((host_eeprom.counter + i - 1) % PAGE_SIZE)] = src[i];
        }
        host_eeprom.busyUntil = host_time_us + host_eeprom.writeCycleUs;
        host_eeprom.pageWrites++;
    }
    return (int)len;
}

int i2c_read_timeout_us(i2c_inst_t *i2c, uint8_t addr, uint8_t *dst, size_t len, bool nostop,
                        unsigned int timeout_us)
{
    (void)nostop;
    (void)timeout_us;
    if (!transfer(i2c, addr, len))
    {
        return PICO_ERROR_GENERIC;
    }

    // The counter wraps from the last byte to the first, as it does on the chip
    for (size_t i = 0; i < len; i++)
    {
        dst[i] = host_eeprom.memory[host_eeprom.counter++];
    }
    return (int)len;
}
