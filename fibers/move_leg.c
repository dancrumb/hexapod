#include <stdlib.h>
#include <math.h>

#include "pico/stdlib.h"
#include "pico/time.h"
#include "hardware/gpio.h"

#include "move_leg.h"
#include "clamp.h"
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

LegState legs[6] = {
    {0, 0, {CENTER_POINT_uS, CENTER_POINT_uS, CENTER_POINT_uS}, {CENTER_POINT_uS, CENTER_POINT_uS, CENTER_POINT_uS}, {1, 1, 1}},
    {0, 1, {CENTER_POINT_uS, CENTER_POINT_uS, CENTER_POINT_uS}, {CENTER_POINT_uS, CENTER_POINT_uS, CENTER_POINT_uS}, {1, 1, 1}},
    {0, 2, {CENTER_POINT_uS, CENTER_POINT_uS, CENTER_POINT_uS}, {CENTER_POINT_uS, CENTER_POINT_uS, CENTER_POINT_uS}, {1, 1, 1}},
    {0, 3, {CENTER_POINT_uS, CENTER_POINT_uS, CENTER_POINT_uS}, {CENTER_POINT_uS, CENTER_POINT_uS, CENTER_POINT_uS}, {1, 1, 1}},
    {0, 4, {CENTER_POINT_uS, CENTER_POINT_uS, CENTER_POINT_uS}, {CENTER_POINT_uS, CENTER_POINT_uS, CENTER_POINT_uS}, {1, 1, 1}},
    {0, 5, {CENTER_POINT_uS, CENTER_POINT_uS, CENTER_POINT_uS}, {CENTER_POINT_uS, CENTER_POINT_uS, CENTER_POINT_uS}, {1, 1, 1}},
};

/**
 * Natural speed is 600°/s or 1666 us/°
 * PW resolution is 5.6 us/°
 *
 * So, a move of +1°/s would mean increasing PW width by 5.6us every 1,000,000 us
 *                                                    or 1  us every   178,571 us
 * This gives us
 *
 * | °/s | ± period |
 * +-----+----------+
 * | 1   | 178,571  |
 * | 2   |  89,286  |
 * | 3   |  59,524  |
 * | 4   |  44,643  |
 */

const uint32_t PERIODS[] = {178571, 89286, 59524, 44643};

Fiber *moveLeg(Fiber *fiber)
{
    hard_assert(fiber->state != NULL);
    LegState *state = fiber->state;
    uint16_t time_since = get_absolute_time() - fiber->added_to_queue;

    // If this isn't true, then I don't understand what absolute_time_t is at all :)
    hard_assert(time_since >= 0);

    // Move towards target position, if not already there
    if (state->target.ankle != state->current.ankle)
    {
        uint32_t period = PERIODS[clamp8(1, 4, state->speed.ankle) - 1];
    }
    if (state->target.hip != state->current.hip)
    {
    }
    if (state->target.knee != state->current.knee)
    {
    }

    return fiber;
}

Fiber *servicePwm(Fiber *fiber)
{
    hard_assert(fiber->state != NULL);
    LegState *legState = fiber->state;
    uint64_t pwmTime = get_absolute_time() - legState->pwmClock;
    JointPins pins = LEG_PINS[legState->legNumber];

    // We've reach the end of the cycle, so restart
    if (pwmTime >= 20000)
    {
        legState->pwmClock = get_absolute_time();
        gpio_put(pins.ankle, true);
        gpio_put(pins.hip, true);
        gpio_put(pins.knee, true);
    }
    return fiber;
}

Fiber *getLegFiber(const int legNumber)
{
    hard_assert(legNumber >= 0 && legNumber <= 5);
    LegState leg = legs[legNumber];
    leg.pwmClock = get_absolute_time();
    return createFiber(moveLeg, &legs[legNumber]);
}