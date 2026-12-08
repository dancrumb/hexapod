#ifndef SERVO_PULSES_H
#define SERVO_PULSES_H

#include <stdint.h>

/**
 * Servo pulses timed by a hardware alarm, so that their widths don't depend
 * on what the rest of the firmware is doing.
 *
 * Every SERVO_CYCLE_uS, all attached pins go high together, and each one
 * goes low again once its pulse width has passed. Pins with the same width
 * go low together. Each pulse uses the width set when its cycle started, so
 * a width set mid-pulse takes effect from the next cycle.
 */

/**
 * SG90 servos expect one pulse every 20 ms
 */
#define SERVO_CYCLE_uS 20000

/**
 * The widest range of pulse widths an SG90 accepts (its extended range)
 */
#define SERVO_MIN_WIDTH_uS 500
#define SERVO_MAX_WIDTH_uS 2500

/**
 * Sets pin up as a low output and adds it to the pins that get pulses, with
 * the given pulse width in µs. Asserts that the pin is a GPIO (0 to 31) and
 * that the width is in range.
 */
void servoAttach(uint8_t pin, uint16_t widthUs);

/**
 * Sets the pulse width, in µs, of an attached pin. Asserts that the pin is
 * attached and that the width is in range.
 */
void servoSetWidth(uint8_t pin, uint16_t widthUs);

/**
 * The pulse width, in µs, of an attached pin, or 0 if it isn't attached
 */
uint16_t servoGetWidth(uint8_t pin);

/**
 * Claims a hardware alarm and starts the pulses: the first cycle starts one
 * cycle from now. Pins can be attached before or after this.
 */
void servoPulsesStart(void);

/**
 * Stops the pulses and releases the alarm, drives every attached pin low and
 * detaches it. With no pulses, the servos stop holding their positions.
 */
void servoPulsesStop(void);

#endif
