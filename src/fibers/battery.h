#ifndef BATTERY_H
#define BATTERY_H

#include <stdbool.h>
#include <stdint.h>

#include "fiber_queue.h"

#define BATTERY_CELL_COUNT 3

/**
 * A cell is low when it falls below this, in mV. It's above the voltage where
 * the board's protection cuts the power (about 3.1 V), to give some warning.
 */
#define CELL_LOW_mV 3400

/**
 * A low cell counts as recovered once every cell is back to this, in mV. The
 * gap stops the error coming and going around CELL_LOW_mV.
 */
#define CELL_RECOVERED_mV 3500

/**
 * The time between samples, and how many are averaged for each check. That's
 * a check every second, so a short dip as the servos start isn't an error.
 */
#define BATTERY_SAMPLE_INTERVAL_uS 100000
#define BATTERY_SAMPLE_COUNT 10

/**
 * Sets up the ADC and creates a fiber that watches the LiPo's three cells.
 *
 * If any is low, it sets the ERROR_LOW_CELL bits (errors.h) to the number of
 * the lowest one: 1 is the cell at the battery's ground end, and 3 the one
 * at its positive end. It clears them once every cell has recovered, or if
 * there's no battery, such as when the Pico is running from USB.
 *
 * errorsInit() must be called before the fiber runs.
 */
Fiber *createBatteryFiber(void);

/**
 * The voltage at the top of each cell in the last check, measured from
 * ground, in mV. The first is cell 1's own voltage and the last is the whole
 * battery's.
 *
 * Returns false, and changes nothing, until the first check is done.
 */
bool batteryTapVoltages(int32_t taps[BATTERY_CELL_COUNT]);

#endif
