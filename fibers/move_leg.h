#ifndef MOVE_LEG_H
#define MOVE_LEG_H

#include <stdint.h>

#include "pico/time.h"
#include "fiber_queue.h"
#include "pins.h"

typedef struct Joints
{
    uint16_t hip;
    uint16_t knee;
    uint16_t ankle;
} Joints;

typedef struct LegState
{
    /**
     * The time that the current PWM cycle started
     */
    absolute_time_t pwmClock;
    /**
     * Which leg this state refers to
     */
    uint8_t legNumber;
    /**
     * The current position of the leg's joints
     */
    Joints current;
    /**
     * The target position of the leg's joints
     */
    Joints target;
    /**
     * The speed of change for the leg's joint positions
     * in °/s
     */
    Joints speed;
} LegState;

/**
 * Maps a joint angle in radians (-π/2 to π/2) to a servo pulse width in µs
 * (1000 to 2000), with 0 rad at 1500 µs.
 */
uint16_t mapAngleToPulseWidth(double angle);

Fiber *getLegFiber(int legNumber);

#endif