#include <stdlib.h>
#include <math.h>

#include "pico/stdlib.h"
#include "pico/time.h"
#include "hardware/gpio.h"

#include "move_leg.h"
#include "fiber_queue.h"

/**
 * We're using SG90 servos:
 *
 * Frequency & Period: 50 Hz (20 ms / 20,000 µs cycle time).
 * Standard Pulse Widths: 1.0 ms (1,000 µs) to 2.0 ms (2,000 µs), which equals a 5% to 10% duty cycle at 50 Hz.
 * Extended Pulse Widths: Often 0.5 ms (500 µs) to 2.5 ms (2,500 µs)—roughly 2.5% to 12.5% duty cycle—on many 9g servos to reach full mechanical travel.
 * Center / Neutral: 1.5 ms (1,500 µs), or a 7.5% duty cycle at 50 Hz.
 *
 * It rotates at a speed of 0.1s/60° or 600°/s
 *
 * 180° range (which we'll take as ±90°)
 */
const uint16_t MINUS90_uS = 1000;
const uint16_t CENTER_POINT_uS = 1500; // this is our 0°
const uint16_t PLUS90_uS = 2000;

const double MIN_ANGLE = -M_PI_2;
const double MAX_ANGLE = M_PI_2;

uint16_t mapAngleToPulseWidth(double angle)
{
    return (uint16_t)(MINUS90_uS + (angle - MIN_ANGLE) / (MAX_ANGLE - MIN_ANGLE) * (PLUS90_uS - MINUS90_uS));
}

/**
 * One state per leg. getLegFiber() sets each one up.
 */
static LegState legs[6];

/**
 * A joint steps 1 µs at a time, and the full 180° range is 1000 µs, so a
 * sweep taking T seconds steps once every T * 1000 µs.
 *
 * | speed  | 180° in | step period (µs) |
 * +--------+---------+------------------+
 * | SLOW   | 8 s     | 8,000            |
 * | NORMAL | 4 s     | 4,000            |
 * | FAST   | 2 s     | 2,000            |
 *
 * SPEED_FULL doesn't step: the servo itself moves at about 600°/s.
 */
static const uint32_t STEP_PERIODS_uS[] = {
    [SPEED_SLOW] = 8000,
    [SPEED_NORMAL] = 4000,
    [SPEED_FAST] = 2000,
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

/**
 * SG90 servos expect one pulse every 20 ms
 */
const int64_t PWM_CYCLE_uS = 20000;

Fiber *moveLeg(Fiber *fiber)
{
    hard_assert(fiber->state != NULL);
    LegState *leg = fiber->state;
    const absolute_time_t now = get_absolute_time();

    for (int joint = 0; joint < JOINT_COUNT; joint++)
    {
        stepJoint(&leg->joints[joint], now);
    }

    // The same fiber drives the servo pulses, so they start and end as close
    // to on time as this fiber gets to run.
    return servicePwm(fiber);
}

Fiber *servicePwm(Fiber *fiber)
{
    hard_assert(fiber->state != NULL);
    LegState *leg = fiber->state;
    const absolute_time_t now = get_absolute_time();
    int64_t elapsed = absolute_time_diff_us(leg->pwmClock, now);

    // We've reached the end of the cycle, so restart
    if (elapsed >= PWM_CYCLE_uS)
    {
        leg->pwmClock = now;
        elapsed = 0;
        for (int joint = 0; joint < JOINT_COUNT; joint++)
        {
            gpio_put(leg->joints[joint].pin, true);
        }
    }

    // End each joint's pulse once it has lasted the joint's pulse width
    for (int joint = 0; joint < JOINT_COUNT; joint++)
    {
        if (elapsed >= leg->joints[joint].current)
        {
            gpio_put(leg->joints[joint].pin, false);
        }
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
    leg->pwmClock = now;
    for (int joint = 0; joint < JOINT_COUNT; joint++)
    {
        leg->joints[joint] = (JointState){
            .pin = jointPins[joint],
            .current = CENTER_POINT_uS,
            .target = CENTER_POINT_uS,
            .speed = SPEED_NORMAL,
            .lastStep = now,
        };
        gpio_init(jointPins[joint]);
        gpio_set_dir(jointPins[joint], GPIO_OUT);
    }

    return createFiber(moveLeg, leg);
}