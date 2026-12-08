#include <stdlib.h>
#include <math.h>

#include "pico/stdlib.h"
#include "pico/time.h"

#include "move_leg.h"
#include "fiber_queue.h"
#include "servo_pulses.h"

const double MIN_ANGLE = -M_PI_2;
const double MAX_ANGLE = M_PI_2;

uint16_t mapAngleToPulseWidth(double angle)
{
    return (uint16_t)(MINUS90_uS + (angle - MIN_ANGLE) / (MAX_ANGLE - MIN_ANGLE) * (PLUS90_uS - MINUS90_uS));
}

LegState legs[6];

/**
 * A joint steps 1 µs at a time, and the full 180° range is 1,900 µs
 * (MINUS90_uS to PLUS90_uS), so a sweep taking T seconds steps once every
 * T / 1,900 s, rounded to the nearest µs.
 *
 * | speed  | 180° in | step period (µs) |
 * +--------+---------+------------------+
 * | SLOW   | 8 s     | 4,211            |
 * | NORMAL | 4 s     | 2,105            |
 * | FAST   | 2 s     | 1,053            |
 *
 * SPEED_FULL doesn't step: the servo itself moves at about 600°/s.
 *
 * These need recalculating if MINUS90_uS or PLUS90_uS change.
 */
static const uint32_t STEP_PERIODS_uS[] = {
    [SPEED_SLOW] = 4211,
    [SPEED_NORMAL] = 2105,
    [SPEED_FAST] = 1053,
};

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

    const uint32_t period = STEP_PERIODS_uS[joint->speed];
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
        leg->joints[joint] = (JointState){
            .pin = jointPins[joint],
            .current = CENTER_POINT_uS,
            .target = MINUS90_uS,
            .speed = SPEED_NORMAL,
            .lastStep = now,
        };
        servoAttach(jointPins[joint], leg->joints[joint].current);
    }

    return createFiber(moveLeg, leg);
}