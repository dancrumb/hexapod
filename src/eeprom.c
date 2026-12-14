#include "eeprom.h"

#include <stdint.h>
#include <string.h>

#include "pico/stdlib.h"
#include "pico/time.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"

#include "pins.h"

#define EEPROM_I2C i2c1

/**
 * The chip's I2C address. A 24LC02B answers whatever its A0-A2 pins are set
 * to; the board ties A0 high, so a plain 24LC02 would answer here too.
 */
#define EEPROM_ADDRESS 0x51

#define EEPROM_BAUD_HZ 400000

/**
 * How long a transfer may take, for each byte on the bus. A byte takes
 * 22.5 µs at 400 kHz, so this is only reached if the bus is stuck.
 */
#define BYTE_TIMEOUT_US 100

/**
 * How long the chip may take to store a page. The datasheet's maximum is 5 ms.
 */
#define WRITE_CYCLE_TIMEOUT_US 10000

/**
 * A transfer of length bytes after the address byte, with room for a
 * repeated start
 */
static uint transferTimeoutUs(size_t length)
{
    return (uint)((length + 2) * BYTE_TIMEOUT_US);
}

static void checkRange(size_t address, size_t length)
{
    hard_assert(address <= EEPROM_SIZE && length <= EEPROM_SIZE - address);
}

/**
 * While it stores a page, the chip doesn't acknowledge its address. Asking it
 * for a byte until it does tells us when it's done.
 */
static bool waitForWriteCycle(void)
{
    const absolute_time_t start = get_absolute_time();
    uint8_t ignored;
    while (i2c_read_timeout_us(EEPROM_I2C, EEPROM_ADDRESS, &ignored, 1, false, transferTimeoutUs(1)) != 1)
    {
        if (absolute_time_diff_us(start, get_absolute_time()) > WRITE_CYCLE_TIMEOUT_US)
        {
            return false;
        }
    }
    return true;
}

void eepromInit(void)
{
    i2c_init(EEPROM_I2C, EEPROM_BAUD_HZ);
    gpio_set_function(EEPROM_SDA, GPIO_FUNC_I2C);
    gpio_set_function(EEPROM_SCL, GPIO_FUNC_I2C);
}

bool eepromRead(size_t address, void *const data, size_t length)
{
    checkRange(address, length);
    if (length == 0)
    {
        return true;
    }

    // Set the chip's address counter, then read on from it without a stop
    // in between
    const uint8_t start = (uint8_t)address;
    if (i2c_write_timeout_us(EEPROM_I2C, EEPROM_ADDRESS, &start, 1, true, transferTimeoutUs(1)) != 1)
    {
        return false;
    }
    return i2c_read_timeout_us(EEPROM_I2C, EEPROM_ADDRESS, data, length, false, transferTimeoutUs(length)) ==
           (int)length;
}

bool eepromWrite(size_t address, const void *const data, size_t length)
{
    checkRange(address, length);

    // The chip stores one page at a time, and a write that runs past the end
    // of a page wraps round to its start, so send each page's part on its own
    const uint8_t *bytes = data;
    while (length > 0)
    {
        const size_t pageLeft = EEPROM_PAGE_SIZE - address % EEPROM_PAGE_SIZE;
        const size_t chunk = length < pageLeft ? length : pageLeft;

        uint8_t message[1 + EEPROM_PAGE_SIZE];
        message[0] = (uint8_t)address;
        memcpy(&message[1], bytes, chunk);
        if (i2c_write_timeout_us(EEPROM_I2C, EEPROM_ADDRESS, message, 1 + chunk, false, transferTimeoutUs(chunk)) !=
                (int)(1 + chunk) ||
            !waitForWriteCycle())
        {
            return false;
        }

        address += chunk;
        bytes += chunk;
        length -= chunk;
    }
    return true;
}
