#ifndef SERVO_PULSES_H
#define SERVO_PULSES_H

#include <stdint.h>

/**
 * Servo pulses timed by a hardware alarm, so that their widths don't depend
 * on what the rest of the firmware is doing.
 *
 * The pulses come out of the shift register outputs
 * (shift_register/shift_register.h), numbered n for Qn. Every
 * SERVO_CYCLE_uS, all attached outputs go high together, and each one goes
 * low again once its pulse width has passed.
 * Outputs with the same width go low together. Each pulse uses the width set
 * when its cycle started, so a width set mid-pulse takes effect from the
 * next cycle.
 *
 * Every edge is a whole frame written to the shift registers, and each frame
 * takes the same time to reach the outputs, so the widths are kept. Pulse
 * ends less than SHIFT_REGISTER_FRAME_uS after the earliest one due go out
 * in its frame, so those pulses come out short by less than a frame time
 * (7 µs at 4 MHz, under 0.7° of servo travel). Otherwise frames would queue
 * behind each other, and a cluster of nearby widths would push the last
 * ones late by a frame time each.
 *
 * This module owns the whole frame: outputs it hasn't attached stay low.
 * shiftRegisterInit() must be called before the pulses start.
 */

/**
 * Servos expect one pulse every 20 ms
 */
#define SERVO_CYCLE_uS 20000

/**
 * The widest range of pulse widths we'll send. It can be more than a servo can
 * turn through, so the defaults are narrower (see MINUS90_uS in move_leg.h).
 */
#define SERVO_MIN_WIDTH_uS 500
#define SERVO_MAX_WIDTH_uS 2500

/**
 * Adds a shift register output to the ones that get pulses, with the given
 * pulse width in µs. It stays low until the next cycle starts. Asserts that
 * the output exists (0 to 23) and that the width is in range.
 */
void servoAttach(uint8_t output, uint16_t widthUs);

/**
 * Sets the pulse width, in µs, of an attached output. Asserts that the
 * output is attached and that the width is in range.
 */
void servoSetWidth(uint8_t output, uint16_t widthUs);

/**
 * The pulse width, in µs, of an attached output, or 0 if it isn't attached
 */
uint16_t servoGetWidth(uint8_t output);

/**
 * Claims a hardware alarm and starts the pulses: the first cycle starts one
 * cycle from now. Outputs can be attached before or after this.
 */
void servoPulsesStart(void);

/**
 * Stops the pulses and releases the alarm, drives every attached output low
 * and detaches it. With no pulses, the servos stop holding their positions.
 */
void servoPulsesStop(void);

#endif
