#ifndef CALIBRATION_H
#define CALIBRATION_H

#include <stdbool.h>

#include "fibers/move_leg.h"

/**
 * The three pulse widths in a ServoCalibration
 */
typedef enum CalibrationPoint
{
    CALIBRATION_MINUS90,
    CALIBRATION_CENTER,
    CALIBRATION_PLUS90,
} CalibrationPoint;

/**
 * A joint's pulse width, in µs, for one of its calibration points
 */
uint16_t calibrationWidth(const JointState *const joint, CalibrationPoint point);

/**
 * Sends the joint to one of its calibration points.
 */
void calibrationMoveTo(JointState *const joint, CalibrationPoint point);

/**
 * Changes one of a joint's calibration points by deltaUs, then sends the
 * joint to it.
 *
 * The new width is clamped so that the calibration stays usable: an end
 * stays within the servo's range (SERVO_MIN_WIDTH_uS to SERVO_MAX_WIDTH_uS)
 * and on its side of the centre, and the centre stays between the ends.
 */
void calibrationAdjust(JointState *const joint, CalibrationPoint point, int deltaUs);

/**
 * Saves every joint's calibration to the EEPROM, for servoConfigLoad() to
 * load at startup. Returns false, and sets ERROR_EEPROM, if the write fails
 * (see servoConfigSave()).
 */
bool calibrationSave(void);

#endif
