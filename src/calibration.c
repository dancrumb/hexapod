#include "calibration.h"

#include <stdint.h>

#include "pico/stdlib.h"
#include "servo_config.h"
#include "servo_pulses.h"

static uint16_t *widthOf(ServoCalibration *const calibration, CalibrationPoint point)
{
    switch (point)
    {
    case CALIBRATION_MINUS90:
        return &calibration->minus90_uS;
    case CALIBRATION_CENTER:
        return &calibration->center_uS;
    case CALIBRATION_PLUS90:
        return &calibration->plus90_uS;
    }
    hard_assert(false);
    return NULL;
}

uint16_t calibrationWidth(const JointState *const joint, CalibrationPoint point)
{
    hard_assert(joint != NULL);
    ServoCalibration calibration = joint->calibration;
    return *widthOf(&calibration, point);
}

void calibrationMoveTo(JointState *const joint, CalibrationPoint point)
{
    hard_assert(joint != NULL);
    joint->target = calibrationWidth(joint, point);
}

void calibrationAdjust(JointState *const joint, CalibrationPoint point, int deltaUs)
{
    hard_assert(joint != NULL);
    ServoCalibration *const calibration = &joint->calibration;
    const int centre = calibration->center_uS;

    int min = SERVO_MIN_WIDTH_uS;
    int max = SERVO_MAX_WIDTH_uS;
    if (point == CALIBRATION_CENTER)
    {
        // Either end can be the lower one: a reversed servo has minus90_uS
        // above its centre
        const int minus90 = calibration->minus90_uS;
        const int plus90 = calibration->plus90_uS;
        min = (minus90 < plus90 ? minus90 : plus90) + 1;
        max = (minus90 < plus90 ? plus90 : minus90) - 1;
    }
    else if (*widthOf(calibration, point) < centre)
    {
        max = centre - 1;
    }
    else
    {
        min = centre + 1;
    }

    int width = *widthOf(calibration, point) + deltaUs;
    width = width < min ? min : width;
    width = width > max ? max : width;
    *widthOf(calibration, point) = (uint16_t)width;

    calibrationMoveTo(joint, point);
}

bool calibrationSave(void)
{
    ServoConfig config;
    for (size_t leg = 0; leg < 6; leg++)
    {
        for (size_t joint = 0; joint < JOINT_COUNT; joint++)
        {
            config[leg][joint] = legs[leg][joint].calibration;
        }
    }

    return servoConfigSave(config);
}
