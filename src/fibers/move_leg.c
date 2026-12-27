#include <stdlib.h>
#include <math.h>

#include "pico/stdlib.h"
#include "pico/time.h"

#include "move_leg.h"
#include "fiber_queue.h"
#include "servo_pulses.h"

const double MAX_ANGLE = M_PI_2;

/*
 * How far past ±π/2 an angle may be and still count as in range: π/2 worked
 * out in float can come out a hair over M_PI_2.
 */
static const double ANGLE_TOLERANCE = 1e-6;

uint16_t mapAngleToPulseWidth(const ServoCalibration *const calibration, double angle)
{
    hard_assert(calibration != NULL);
    // The servos only turn ±90°. Fail here, rather than send a joint towards
    // a width it can't reach. (A NaN angle fails this too.)
    hard_assert(fabs(angle) <= MAX_ANGLE + ANGLE_TOLERANCE);

    // The end of the range on the angle's side of the centre. Signed, so a
    // servo whose widths fall as the angle rises works too.
    const double end = angle < 0 ? calibration->minus90_uS : calibration->plus90_uS;
    const double centre = calibration->center_uS;

    // Round rather than truncate: an angle that should land exactly on a
    // whole µs can come out a hair under it in floating point.
    return (uint16_t)lround(centre + fabs(angle) / MAX_ANGLE * (end - centre));
}

Legs legs;

/**
 * When each leg's servos are due to start
 */
static absolute_time_t startTimes[6];

/**
 * How long each speed takes to sweep the full 180°, in µs.
 *
 * SPEED_FULL doesn't step: the servo itself moves at about 375°/s (an MG995 at 6 V).
 */
static const uint32_t SWEEP_TIMES_uS[] = {
    [SPEED_SLOW] = 8000000,
    [SPEED_NORMAL] = 4000000,
    [SPEED_FAST] = 2000000,
};

/**
 * The µs between the joint's calibrated centre and the end of the half of
 * its range that its next step is in: the half on the joint's side of the
 * centre or, from the centre itself, the half it's heading into.
 *
 * Asserts that the calibration has its ends either side of its centre.
 */
static uint32_t halfRange(const JointState *const joint)
{
    const ServoCalibration *calibration = &joint->calibration;
    const int32_t centre = calibration->center_uS;
    const int32_t from = joint->current != centre ? joint->current : joint->target;

    // Either end can be the one below the centre: a reversed servo has
    // minus90_uS above it
    const bool belowCentre = from < centre;
    const bool minus90BelowCentre = calibration->minus90_uS < centre;
    const int32_t end = belowCentre == minus90BelowCentre ? calibration->minus90_uS : calibration->plus90_uS;
    hard_assert(end != centre && (end < centre) == belowCentre);

    return (uint32_t)abs(end - centre);
}

/**
 * A joint steps 1 µs at a time, and each half of its range is 90°, so at a
 * speed that sweeps 180° in T it steps once every (T / 2) / halfRange,
 * rounded to the nearest µs. On a joint whose centre isn't halfway between
 * its ends, the two halves step at different rates but take the same time.
 */
static uint32_t stepPeriod(const JointState *const joint)
{
    const uint32_t half = halfRange(joint);
    return (SWEEP_TIMES_uS[joint->speed] / 2 + half / 2) / half;
}

void stepJoint(JointState *const joint, const absolute_time_t now)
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

    const uint32_t period = stepPeriod(joint);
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

Fiber *moveLeg(Fiber *const fiber)
{
    hard_assert(fiber->state != NULL);
    JointState *leg = fiber->state;
    const absolute_time_t now = get_absolute_time();

    // An output has no width until it's attached
    if (servoGetWidth(leg[HIP].pin) == 0)
    {
        const uint8_t legNumber = leg[HIP].pin / JOINT_COUNT;
        if (absolute_time_diff_us(startTimes[legNumber], now) < 0)
        {
            return fiber;
        }
        for (int joint = 0; joint < JOINT_COUNT; joint++)
        {
            servoAttach(leg[joint].pin, leg[joint].current);
            leg[joint].lastStep = now;
        }
    }

    for (int joint = 0; joint < JOINT_COUNT; joint++)
    {
        stepJoint(&leg[joint], now);
        servoSetWidth(leg[joint].pin, leg[joint].current);
    }

    return fiber;
}

Fiber *getLegFiber(const uint8_t legNumber, const ServoCalibration calibrations[JOINT_COUNT])
{
    hard_assert(legNumber <= 5);
    hard_assert(calibrations != NULL);

    JointState *leg = legs[legNumber];
    const absolute_time_t now = get_absolute_time();

    for (int joint = 0; joint < JOINT_COUNT; joint++)
    {
        const ServoCalibration calibration = calibrations[joint];
        const uint8_t pin = legNumber * JOINT_COUNT + joint;

        leg[joint] = (JointState){
            .pin = pin,
            .current = calibration.center_uS,
            .target = calibration.center_uS,
            .calibration = calibration,
            .speed = SPEED_NORMAL,
            .lastStep = now,
        };
    }
    startTimes[legNumber] = delayed_by_us(now, (uint64_t)legNumber * LEG_START_INTERVAL_uS);

    return createFiber(moveLeg, leg);
}