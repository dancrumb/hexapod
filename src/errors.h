#ifndef ERRORS_H
#define ERRORS_H

#include <stdint.h>

/**
 * The error states the hexapod is in, as a 32-bit mask. Each error has one
 * bit, except ERROR_LOW_CELL, which has two. While any bit is set, the error
 * LED (ERROR_LED in pins.h) is on.
 */

/**
 * The EEPROM is missing, or didn't respond to a read or a write
 */
#define ERROR_EEPROM 0x00000001u

/**
 * Two bits that hold the number of the battery cell with a low voltage, 1 to
 * 3, or 0 if none is low. If several are, it's the lowest (see
 * fibers/battery.h).
 */
#define ERROR_LOW_CELL_SHIFT 1u
#define ERROR_LOW_CELL_MASK (3u << ERROR_LOW_CELL_SHIFT)

/**
 * The calibrations saved in the EEPROM are damaged, so the defaults are in
 * use. Saving calibrations clears it.
 */
#define ERROR_CALIBRATION 0x00000008u

/**
 * Sets up the error LED's pin, off. Call it before setting an error.
 */
void errorsInit(void);

/**
 * Sets the given error bits, and turns the LED on
 */
void errorSet(uint32_t errors);

/**
 * Clears the given error bits, and turns the LED off if none are left
 */
void errorClear(uint32_t errors);

/**
 * The error bits that are set, or 0 if there are none
 */
uint32_t errorsGet(void);

#endif
