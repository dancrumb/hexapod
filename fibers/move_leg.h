#ifndef MOVE_LEG_H
#define MOVE_LEG_H

#include <stdint.h>

#include "pico/time.h"
#include "fiber_queue.h"
#include "pins.h"

/**
 * The joints on a leg, used to index LegState.joints
 */
typedef enum JointId
{
    HIP,
    KNEE,
    ANKLE,
    JOINT_COUNT
} JointId;

/**
 * How fast a joint moves towards its target, given as the time to sweep the
 * full 180° range
 */
typedef enum JointSpeed
{
    SPEED_SLOW,   // 180° in 8 s
    SPEED_NORMAL, // 180° in 4 s
    SPEED_FAST,   // 180° in 2 s
    SPEED_FULL,   // as fast as the servo can go (about 180° in 0.3 s)
    JOINT_SPEED_COUNT
} JointSpeed;

typedef struct JointState
{
    /**
     * The GPIO pin driving this joint's servo
     */
    uint8_t pin;
    /**
     * The current position of the joint, as a pulse width in µs
     */
    uint16_t current;
    /**
     * The position the joint is moving to, as a pulse width in µs
     */
    uint16_t target;
    /**
     * How fast the joint moves towards its target
     */
    JointSpeed speed;
    /**
     * When the joint last moved 1 µs towards its target, or last found
     * itself already there
     */
    absolute_time_t lastStep;
} JointState;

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
     * The leg's joints, indexed by JointId
     */
    JointState joints[JOINT_COUNT];
} LegState;

/**
 * Maps a joint angle in radians (-π/2 to π/2) to a servo pulse width in µs
 * (1000 to 2000), with 0 rad at 1500 µs.
 */
uint16_t mapAngleToPulseWidth(double angle);

/**
 * Moves a joint 1 µs towards its target if a full step period for its speed
 * has passed since its last step. A joint already at its target doesn't
 * move, but its step clock restarts, so the first step towards a new target
 * comes one full period after the target is set.
 *
 * At SPEED_FULL there's no stepping: the joint jumps straight to its target
 * and the servo moves there as fast as it can.
 *
 * Asserts that the joint's speed is a JointSpeed.
 */
void stepJoint(JointState *joint, absolute_time_t now);

/**
 * Fiber handler for a leg: steps each joint towards its target, then calls
 * servicePwm() to drive the servo pulses.
 */
Fiber *moveLeg(Fiber *fiber);

/**
 * Fiber handler that drives a leg's servo pulses in software. Every 20 ms,
 * all of the leg's pins go high, and each pin goes low again once the
 * joint's current pulse width (in µs) has passed. A pulse can run long by
 * up to the time between two runs of this handler.
 */
Fiber *servicePwm(Fiber *fiber);

/**
 * Sets up leg legNumber (0 to 5) with every joint centred at SPEED_NORMAL and
 * its pin set as an output, and returns a fiber that moves it.
 */
Fiber *getLegFiber(uint8_t legNumber);

#endif