#include <stdlib.h>
#include <math.h>

#include "pico/stdlib.h"
#include "pico/time.h"

#include "move_leg.h"
#include "fiber_queue.h"
#include "servo_pulses.h"

const double MIN_ANGLE = -M_PI_2;
const double MAX_ANGLE = M_PI_2;

/*
 * How far past ±π/2 an angle may be and still count as in range: π/2 worked
 * out in float can come out a hair over M_PI_2.
 */
static const double ANGLE_TOLERANCE = 1e-6;

uint16_t mapAngleToPulseWidth(double angle)
{
    // The servos only turn ±90°. Fail here, rather than send a joint towards
    // a width it can't reach. (A NaN angle fails this too.)
    hard_assert(fabs(angle) <= MAX_ANGLE + ANGLE_TOLERANCE);

    // Round rather than truncate: an angle that should land exactly on a
    // whole µs can come out a hair under it in floating point.
    return (uint16_t)lround(MINUS90_uS + (angle - MIN_ANGLE) / (MAX_ANGLE - MIN_ANGLE) * (PLUS90_uS - MINUS90_uS));
}

LegState legs[6];

/**
 * How long each speed takes to sweep the full 180°, in µs.
 *
 * SPEED_FULL doesn't step: the servo itself moves at about 600°/s.
 */
static const uint32_t SWEEP_TIMES_uS[] = {
    [SPEED_SLOW] = 8000000,
    [SPEED_NORMAL] = 4000000,
    [SPEED_FAST] = 2000000,
};

/**
 * A joint steps 1 µs at a time across the full range, MINUS90_uS to
 * PLUS90_uS, so a sweep taking T steps once every T / range, rounded to the
 * nearest µs. Worked out here so it follows any change to the range.
 */
static uint32_t stepPeriod(JointSpeed speed)
{
    const uint32_t range = PLUS90_uS - MINUS90_uS;
    return (SWEEP_TIMES_uS[speed] + range / 2) / range;
}

void stepJoint(JointState *joint, const absolute_time_t now)
{
    hard_assert(joint != NULL);
    hard_assert(joint->speed < JOINT_SPEED_COUNT);

    if (joint->current == joint->target)
    {
        joint->lastStep = now;
        return;
    }

    if (joint->speed == SPEED_FULL)
    {
        joint->current = joint->target;
        joint->lastStep = now;
        return;
    }

    const uint32_t period = stepPeriod(joint->speed);
    if (absolute_time_diff_us(joint->lastStep, now) < period)
    {
        return;
    }

    if (joint->current < joint->target)
    {
        joint->current++;
    }
    else
    {
        joint->current--;
    }
    joint->lastStep = now;
}

Fiber *moveLeg(Fiber *fiber)
{
    hard_assert(fiber->state != NULL);
    LegState *leg = fiber->state;
    const absolute_time_t now = get_absolute_time();

    for (int joint = 0; joint < JOINT_COUNT; joint++)
    {
        stepJoint(&leg->joints[joint], now);
        servoSetWidth(leg->joints[joint].pin, leg->joints[joint].current);
    }

    return fiber;
}

Fiber *getLegFiber(const uint8_t legNumber)
{
    hard_assert(legNumber <= 5);

    LegState *leg = &legs[legNumber];
    const absolute_time_t now = get_absolute_time();
    const JointPins pins = LEG_PINS[legNumber];
    const uint8_t jointPins[JOINT_COUNT] = {
        [HIP] = pins.hip,
        [KNEE] = pins.knee,
        [ANKLE] = pins.ankle,
    };

    leg->legNumber = legNumber;
    for (int joint = 0; joint < JOINT_COUNT; joint++)
    {
        const ServoCalibration calibration = {
            .minus90_uS = MINUS90_uS,
            .center_uS = CENTER_POINT_uS,
            .plus90_uS = PLUS90_uS,
        };
        leg->joints[joint] = (JointState){
            .pin = jointPins[joint],
            .current = calibration.center_uS,
            .target = calibration.center_uS,
            .calibration = calibration,
            .speed = SPEED_NORMAL,
            .lastStep = now,
        };
        servoAttach(jointPins[joint], leg->joints[joint].current);
    }

    return createFiber(moveLeg, leg);
}