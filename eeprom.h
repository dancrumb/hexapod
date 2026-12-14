#ifndef EEPROM_H
#define EEPROM_H

#include <stdbool.h>
#include <stddef.h>

/**
 * The 24LC02B EEPROM on I2C1, which keeps its contents without power.
 *
 * Reads and writes block until they finish. A write waits for the chip to
 * store each page it sends, up to 5 ms a page, so writing all of the EEPROM
 * takes about 160 ms. Every byte can be written about a million times.
 */

/**
 * Bytes the EEPROM holds, at addresses 0 to EEPROM_SIZE - 1
 */
#define EEPROM_SIZE 256

/**
 * Bytes the chip stores in one write cycle. Pages start at multiples of this.
 */
#define EEPROM_PAGE_SIZE 8

/**
 * Sets up I2C1 and its pins (see pins.h). Call it before reading or writing.
 */
void eepromInit(void);

/**
 * Reads length bytes, starting at address, into data. Asserts that they are
 * all in the EEPROM.
 *
 * Returns false if the chip doesn't respond, and data may then be partly
 * filled.
 */
bool eepromRead(size_t address, void *const data, size_t length);

/**
 * Writes length bytes from data, starting at address, and waits for the
 * chip to store them. Asserts that they all fit in the EEPROM.
 *
 * Returns false if the chip doesn't respond, or doesn't finish storing a
 * page in time. The pages before that one have been written, but that one
 * and the rest may hold old data, new data or a mix.
 */
bool eepromWrite(size_t address, const void *const data, size_t length);

#endif
