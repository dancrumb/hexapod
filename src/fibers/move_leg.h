#ifndef MOVE_LEG_H
#define MOVE_LEG_H

#include <stdint.h>

#include "pico/time.h"
#include "fiber_queue.h"

/**
 * The calibration a servo has until its own is saved.
 *
 * We're using MG995 servos, which take a pulse every 20 ms (50 Hz) and are
 * centred at about 1500 µs. Sources disagree on how far they turn (120° or
 * 180°) and on the widths that reach the ends. So these defaults are
 * provisional: they keep to the standard 1000 to 2000 µs, to avoid driving a
 * servo into its end stop. Until a joint is calibrated, its ±90° positions
 * may fall short of 90°. Calibration can widen them, up to
 * SERVO_MIN_WIDTH_uS and SERVO_MAX_WIDTH_uS (servo_pulses.h).
 */
static const uint16_t MINUS90_uS = 1000;
static const uint16_t CENTER_POINT_uS = 1500; // this is our 0°
static const uint16_t PLUS90_uS = 2000;

/**
 * The joints on a leg, used to index Legs[legNumber]. The servos are wired
 * to the shift register outputs in this order, so the order matters: see
 * getLegFiber().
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
    SPEED_FULL,   // as fast as the servo can go (about 180° in 0.5 s)
    JOINT_SPEED_COUNT
} JointSpeed;

typedef struct ServoCalibration
{
    uint16_t minus90_uS;
    uint16_t center_uS;
    uint16_t plus90_uS;
} ServoCalibration;

typedef struct JointState
{
    /**
     * The shift register output (n for Qn) driving this joint's servo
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
     * The calibration for this joint's servo
     */
    ServoCalibration calibration;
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

typedef JointState Legs[6][JOINT_COUNT];

/**
 * Maps a joint angle in radians (-π/2 to π/2) to a pulse width in µs for a
 * servo with the given calibration, rounded to the nearest µs. 0 rad is the
 * calibrated centre, and each half of the range is linear on its own: -π/2
 * to 0 maps onto minus90_uS to center_uS, and 0 to π/2 onto center_uS to
 * plus90_uS. So a servo whose centre isn't halfway between its ends, or
 * whose widths fall as the angle rises, still gets the angle asked for.
 *
 * An angle outside -π/2..π/2, beyond a tiny allowance for rounding, fails a
 * hard_assert: the servos can't reach it.
 */
uint16_t mapAngleToPulseWidth(const ServoCalibration *const calibration, double angle);

/**
 * Moves a joint 1 µs towards its target if a full step period has passed
 * since its last step. A joint already at its target doesn't move, but its
 * step clock restarts, so the first step towards a new target comes one full
 * period after the target is set.
 *
 * The period comes from the joint's speed and its calibration, so that each
 * 90° half of its range, centre to end, takes half the speed's sweep time.
 * A joint moves at the same angular speed whatever its calibration, and on
 * either side of a centre that isn't halfway between its ends.
 *
 * At SPEED_FULL there's no stepping: the joint jumps straight to its target
 * and the servo moves there as fast as it can.
 *
 * Asserts that the joint's speed is a JointSpeed and, unless the joint is
 * at its target or at SPEED_FULL, that its calibration has its ends either
 * side of its centre.
 */
void stepJoint(JointState *const joint, absolute_time_t now);

/**
 * The time between one leg's servos starting and the next leg's. A servo
 * draws the most current as it starts to move, and a leg takes less than this
 * to reach its centre, so only one leg's servos draw that current at a time.
 */
#define LEG_START_INTERVAL_uS 500000

/**
 * Fiber handler for a leg. Once the leg is due to start, attaches its joints'
 * outputs to the servo pulses. From then on, steps each joint towards its
 * target, then sets the joint's servo pulse width to its new position. The
 * pulses themselves come from servo_pulses.c.
 */
Fiber *moveLeg(Fiber *const fiber);

/**
 * Sets up leg legNumber (0 to 5) with the given calibrations, one per joint
 * in JointId order, and every joint at its calibrated centre at
 * SPEED_NORMAL. Returns a fiber that moves the leg.
 *
 * The servos get no pulses until the fiber starts them, legNumber *
 * LEG_START_INTERVAL_uS from now, so that the legs start one at a time. The
 * leg's state is ready straight away, so it can be calibrated, saved or
 * dumped before then.
 *
 * Each leg's servos are on the next JOINT_COUNT shift register outputs, in
 * JointId order: leg n's hip is on Q(3n), its knee on Q(3n+1) and its ankle
 * on Q(3n+2).
 */
Fiber *getLegFiber(uint8_t legNumber, const ServoCalibration calibrations[JOINT_COUNT]);

/**
 * One state per leg, defined in move_leg.c. getLegFiber() sets each one up.
 */
extern Legs legs;

#endif