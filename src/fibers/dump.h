#ifndef DUMP_H
#define DUMP_H

#include "fiber_queue.h"
#include "fibers/console.h"

/**
 * Creates a fiber that prints the state and the calibration of every servo,
 * and the calibrations saved in the EEPROM (servo_config.h), as three tables, on the console
 * that prints messages.
 *
 * The fiber runs once. It queues the whole dump in one go, so every line
 * shows the same moment, then frees itself and leaves the fiber queue.
 * Reading the EEPROM blocks for about 3 ms.
 */
Fiber *createDumpFiber(MessageQueue *const messages);

Fiber *dumpFiberHandler(Fiber *const fiber);

#endif
