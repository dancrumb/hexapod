#include <math.h>
#include <stdint.h>
#include <stdlib.h>

#include <cmocka.h>

#include "pico/stdlib.h"
#include "fibers/move_leg.h"
#include "servo_pulses.h"

/*
 * mapAngleToPulseWidth() maps 0 rad onto the calibration's centre, and each
 * half of -π/2..π/2 linearly onto the widths between the centre and that
 * end. The result is rounded to a whole number of µs, so an angle whose
 * exact pulse width is fractional may come out up to 0.5 µs off. The tests
 * below allow 1 µs.
 *
 * DEFAULT is the global calibration every joint starts with. UNEVEN has its
 * centre off the midpoint of its ends, with a different number of µs per
 * degree on each side. REVERSED is a servo whose widths fall as the angle
 * rises.
 */
#define DEG(d) ((d) * M_PI / 180.0)

static const ServoCalibration DEFAULT = {.minus90_uS = MINUS90_uS, .center_uS = CENTER_POINT_uS, .plus90_uS = PLUS90_uS};
static const ServoCalibration UNEVEN = {.minus90_uS = 600, .center_uS = 1400, .plus90_uS = 2300};
static const ServoCalibration REVERSED = {.minus90_uS = 2400, .center_uS = 1500, .plus90_uS = 600};

static const ServoCalibration *const CALIBRATIONS[] = {&DEFAULT, &UNEVEN, &REVERSED};
#define CALIBRATION_COUNT (sizeof(CALIBRATIONS) / sizeof(CALIBRATIONS[0]))

/* The exact (unrounded) pulse width for an angle in degrees. */
static double exact_pulse_width(const ServoCalibration *cal, double degrees)
{
    const double end = degrees < 0 ? cal->minus90_uS : cal->plus90_uS;
    return cal->center_uS + fabs(degrees) / 90.0 * (end - cal->center_uS);
}

/* -90°, 0° and +90° map exactly onto the calibration's three widths. */
static void test_calibration_points_are_exact(void **state)
{
    (void)state;
    for (size_t i = 0; i < CALIBRATION_COUNT; i++)
    {
        const ServoCalibration *cal = CALIBRATIONS[i];
        assert_uint_equal(cal->minus90_uS, mapAngleToPulseWidth(cal, -M_PI_2));
        assert_uint_equal(cal->center_uS, mapAngleToPulseWidth(cal, 0.0));
        assert_uint_equal(cal->plus90_uS, mapAngleToPulseWidth(cal, M_PI_2));
    }
}

/* ±45° are halfway between the centre and each end, even when the centre isn't the midpoint. */
static void test_plus_and_minus_45(void **state)
{
    (void)state;
    assert_double_equal(1000, mapAngleToPulseWidth(&UNEVEN, -M_PI_4), 1.0);
    assert_double_equal(1850, mapAngleToPulseWidth(&UNEVEN, M_PI_4), 1.0);
    assert_double_equal(1950, mapAngleToPulseWidth(&REVERSED, -M_PI_4), 1.0);
    assert_double_equal(1050, mapAngleToPulseWidth(&REVERSED, M_PI_4), 1.0);
}

/* Angles that land on a whole number of µs must map exactly. */
static void test_whole_microsecond_angles_are_exact(void **state)
{
    (void)state;
    for (size_t i = 0; i < CALIBRATION_COUNT; i++)
    {
        const ServoCalibration *cal = CALIBRATIONS[i];
        int checked = 0;
        for (int degrees = -90; degrees <= 90; degrees++)
        {
            double exact = exact_pulse_width(cal, degrees);
            if (fabs(exact - round(exact)) < 1e-9)
            {
                assert_uint_equal((uint16_t)round(exact), mapAngleToPulseWidth(cal, DEG(degrees)));
                checked++;
            }
        }
        /* At least -90°, 0° and +90°, which are whole by definition. */
        assert_true(checked >= 3);
    }
}

/* Every whole degree in range is within 1 µs of the exact value. */
static void test_every_degree_is_within_1us(void **state)
{
    (void)state;
    for (size_t i = 0; i < CALIBRATION_COUNT; i++)
    {
        const ServoCalibration *cal = CALIBRATIONS[i];
        for (int degrees = -90; degrees <= 90; degrees++)
        {
            assert_double_equal(exact_pulse_width(cal, degrees), mapAngleToPulseWidth(cal, DEG(degrees)), 1.0);
        }
    }
}

/* With the default calibration, equal and opposite angles sit equally far either side of the centre. */
static void test_default_is_symmetric_about_centre(void **state)
{
    (void)state;
    for (int degrees = 1; degrees <= 90; degrees++)
    {
        double above = mapAngleToPulseWidth(&DEFAULT, DEG(degrees)) - CENTER_POINT_uS;
        double below = CENTER_POINT_uS - mapAngleToPulseWidth(&DEFAULT, DEG(-degrees));
        assert_true(fabs(above - below) <= 1.0);
    }
}

/* Angles the servos can't reach fail a hard_assert, as does a missing calibration. */
static void test_out_of_range_angles_are_rejected(void **state)
{
    (void)state;
    expect_assert_failure(mapAngleToPulseWidth(&DEFAULT, M_PI_2 + 0.01));
    expect_assert_failure(mapAngleToPulseWidth(&DEFAULT, -M_PI_2 - 0.01));
    expect_assert_failure(mapAngleToPulseWidth(&DEFAULT, M_PI));
    expect_assert_failure(mapAngleToPulseWidth(&DEFAULT, NAN));
    expect_assert_failure(mapAngleToPulseWidth(NULL, 0.0));
}

/* ±π/2 worked out in float is a hair over M_PI_2, and still allowed. */
static void test_float_rounded_90_is_allowed(void **state)
{
    (void)state;
    assert_uint_equal(PLUS90_uS, mapAngleToPulseWidth(&DEFAULT, (float)M_PI_2));
    assert_uint_equal(MINUS90_uS, mapAngleToPulseWidth(&DEFAULT, -(float)M_PI_2));
}

/* The width only ever moves one way as the angle rises: up, or down for a reversed servo. */
static void test_monotonic_in_angle(void **state)
{
    (void)state;
    for (size_t i = 0; i < CALIBRATION_COUNT; i++)
    {
        const ServoCalibration *cal = CALIBRATIONS[i];
        const int direction = cal->plus90_uS > cal->minus90_uS ? 1 : -1;
        int previous = mapAngleToPulseWidth(cal, -M_PI_2);
        for (int step = 1; step <= 1800; step++)
        {
            int current = mapAngleToPulseWidth(cal, -M_PI_2 + step * (M_PI / 1800));
            assert_true((current - previous) * direction >= 0);
            previous = current;
        }
    }
}

/*
 * stepJoint() moves a joint 1 µs towards its target once a full period for
 * its speed has passed since lastStep. The periods, in µs, are each speed's
 * time for the full range (MINUS90_uS to PLUS90_uS) divided by the range,
 * rounded to the nearest µs.
 */
#define RANGE_uS (PLUS90_uS - MINUS90_uS)
#define PERIOD_FOR(sweep_us) (((sweep_us) + RANGE_uS / 2) / RANGE_uS)
#define PERIOD_SLOW PERIOD_FOR(8000000)
#define PERIOD_NORMAL PERIOD_FOR(4000000)
#define PERIOD_FAST PERIOD_FOR(2000000)

/* An arbitrary time for the joint's last step. */
#define T0 1000000

static JointState joint(uint16_t current, uint16_t target, JointSpeed speed)
{
    return (JointState){.pin = 7, .current = current, .target = target, .speed = speed, .lastStep = T0};
}

static void test_step_waits_for_a_full_period(void **state)
{
    (void)state;
    JointState j = joint(1500, 1600, SPEED_NORMAL);
    stepJoint(&j, T0 + PERIOD_NORMAL - 1);
    assert_uint_equal(1500, j.current);
    assert_uint_equal(T0, j.lastStep);
}

static void test_step_moves_1us_up_towards_target(void **state)
{
    (void)state;
    JointState j = joint(1500, 1600, SPEED_NORMAL);
    stepJoint(&j, T0 + PERIOD_NORMAL);
    assert_uint_equal(1501, j.current);
    assert_uint_equal(T0 + PERIOD_NORMAL, j.lastStep);
}

static void test_step_moves_1us_down_towards_target(void **state)
{
    (void)state;
    JointState j = joint(1500, 1400, SPEED_NORMAL);
    stepJoint(&j, T0 + PERIOD_NORMAL);
    assert_uint_equal(1499, j.current);
    assert_uint_equal(T0 + PERIOD_NORMAL, j.lastStep);
}

/* However late the call, a joint moves at most 1 µs per call. */
static void test_step_moves_only_1us_when_late(void **state)
{
    (void)state;
    JointState j = joint(1500, 1600, SPEED_NORMAL);
    stepJoint(&j, T0 + 10 * PERIOD_NORMAL);
    assert_uint_equal(1501, j.current);
}

static void test_step_period_depends_on_speed(void **state)
{
    (void)state;
    JointState j = joint(1500, 1600, SPEED_SLOW);
    stepJoint(&j, T0 + PERIOD_SLOW - 1);
    assert_uint_equal(1500, j.current);
    stepJoint(&j, T0 + PERIOD_SLOW);
    assert_uint_equal(1501, j.current);

    j = joint(1500, 1600, SPEED_FAST);
    stepJoint(&j, T0 + PERIOD_FAST - 1);
    assert_uint_equal(1500, j.current);
    stepJoint(&j, T0 + PERIOD_FAST);
    assert_uint_equal(1501, j.current);
}

/* Returns how long, in µs, a joint takes to sweep the full 180° at the given speed. */
static absolute_time_t sweep_time(JointSpeed speed, absolute_time_t period)
{
    JointState j = joint(MINUS90_uS, PLUS90_uS, speed);
    absolute_time_t now = T0;
    while (j.current != j.target)
    {
        now += period;
        stepJoint(&j, now);
    }
    return now - T0;
}

/* The full 180° (MINUS90_uS to PLUS90_uS) takes 8 s, 4 s or 2 s, to within 1 ms. */
static void test_sweep_times(void **state)
{
    (void)state;
    assert_in_range(sweep_time(SPEED_SLOW, PERIOD_SLOW), 8000000 - 1000, 8000000 + 1000);
    assert_in_range(sweep_time(SPEED_NORMAL, PERIOD_NORMAL), 4000000 - 1000, 4000000 + 1000);
    assert_in_range(sweep_time(SPEED_FAST, PERIOD_FAST), 2000000 - 1000, 2000000 + 1000);
}

/* At full speed a joint jumps straight to its target, without waiting. */
static void test_full_speed_jumps_to_target(void **state)
{
    (void)state;
    JointState j = joint(1000, 2000, SPEED_FULL);
    stepJoint(&j, T0);
    assert_uint_equal(2000, j.current);
    assert_uint_equal(T0, j.lastStep);

    j = joint(2000, 1000, SPEED_FULL);
    stepJoint(&j, T0 + 1);
    assert_uint_equal(1000, j.current);
    assert_uint_equal(T0 + 1, j.lastStep);
}

static void test_step_rejects_unknown_speed(void **state)
{
    (void)state;
    JointState j = joint(1500, 1600, JOINT_SPEED_COUNT);
    expect_assert_failure(stepJoint(&j, T0 + PERIOD_SLOW));
}

/* Repeated steps a period apart walk the joint to its target and stop there. */
static void test_step_reaches_target_and_stops(void **state)
{
    (void)state;
    JointState j = joint(1500, 1503, SPEED_FAST);
    absolute_time_t now = T0;
    for (int i = 0; i < 5; i++)
    {
        now += PERIOD_FAST;
        stepJoint(&j, now);
    }
    assert_uint_equal(1503, j.current);
}

/* At its target, a joint stays put but its step clock restarts. */
static void test_step_at_target_restarts_clock(void **state)
{
    (void)state;
    JointState j = joint(1500, 1500, SPEED_NORMAL);
    stepJoint(&j, T0 + 5 * PERIOD_NORMAL);
    assert_uint_equal(1500, j.current);
    assert_uint_equal(T0 + 5 * PERIOD_NORMAL, j.lastStep);

    /* A new target set now is first stepped towards one full period later. */
    j.target = 1600;
    stepJoint(&j, T0 + 6 * PERIOD_NORMAL - 1);
    assert_uint_equal(1500, j.current);
    stepJoint(&j, T0 + 6 * PERIOD_NORMAL);
    assert_uint_equal(1501, j.current);
}

static void test_step_leaves_pin_target_and_speed_alone(void **state)
{
    (void)state;
    JointState j = joint(1500, 1600, SPEED_FAST);
    stepJoint(&j, T0 + PERIOD_FAST);
    assert_uint_equal(7, j.pin);
    assert_uint_equal(1600, j.target);
    assert_uint_equal(SPEED_FAST, j.speed);
}

static void test_get_leg_fiber_sets_up_leg(void **state)
{
    (void)state;
    for (int legNumber = 0; legNumber < 6; legNumber++)
    {
        Fiber *fiber = getLegFiber(legNumber);
        assert_non_null(fiber);
        JointState *leg = fiber->state;
        assert_non_null(leg);

        // Each leg's servos are on the next three outputs, as hip, knee, ankle
        assert_uint_equal(3 * legNumber, leg[HIP].pin);
        assert_uint_equal(3 * legNumber + 1, leg[KNEE].pin);
        assert_uint_equal(3 * legNumber + 2, leg[ANKLE].pin);
        for (int j = 0; j < JOINT_COUNT; j++)
        {
            assert_uint_equal(CENTER_POINT_uS, leg[j].current);
            assert_uint_equal(CENTER_POINT_uS, leg[j].target);
            assert_uint_equal(SPEED_NORMAL, leg[j].speed);
        }

        free(fiber);
    }
}

static void test_get_leg_fiber_gives_each_leg_its_own_state(void **state)
{
    (void)state;
    Fiber *first = getLegFiber(0);
    Fiber *second = getLegFiber(1);
    assert_ptr_not_equal(first->state, second->state);
    free(first);
    free(second);
}

static void test_get_leg_fiber_rejects_bad_leg_numbers(void **state)
{
    (void)state;
    expect_assert_failure(getLegFiber(-1));
    expect_assert_failure(getLegFiber(6));
}

/*
 * Servo pulses. Each test sets up leg 0, then checks what it has told the
 * servo pulses (servo_pulses.c, which has its own tests).
 */
static Fiber *leg_fiber;

static int set_up_leg(void **state)
{
    (void)state;
    host_time_us = T0;
    leg_fiber = getLegFiber(0);
    return 0;
}

static int tear_down_leg(void **state)
{
    (void)state;
    free(leg_fiber);
    leg_fiber = NULL;
    servoPulsesStop();
    host_time_us = 0;
    return 0;
}

/* getLegFiber() attaches each joint's output at the centre position. */
static void test_get_leg_fiber_attaches_servos(void **state)
{
    (void)state;
    // Leg 0's hip, knee and ankle are on Q0, Q1 and Q2
    for (int pin = 0; pin < 3; pin++)
    {
        assert_uint_equal(CENTER_POINT_uS, servoGetWidth(pin));
    }
}

/* The leg fiber's handler, moveLeg, sets each servo's width to its joint's position. */
static void test_move_leg_sets_servo_widths(void **state)
{
    (void)state;
    JointState *leg = leg_fiber->state;
    leg[HIP].current = leg[HIP].target = 1000;
    leg[KNEE].current = leg[KNEE].target = 1500;
    leg[ANKLE].current = leg[ANKLE].target = 2000;

    assert_ptr_equal(leg_fiber, leg_fiber->handler(leg_fiber));
    assert_uint_equal(1000, servoGetWidth(leg[HIP].pin));
    assert_uint_equal(1500, servoGetWidth(leg[KNEE].pin));
    assert_uint_equal(2000, servoGetWidth(leg[ANKLE].pin));
}

/* moveLeg steps a joint before passing on its width. */
static void test_move_leg_passes_on_stepped_position(void **state)
{
    (void)state;
    JointState *leg = leg_fiber->state;
    leg[HIP].target = MINUS90_uS;
    host_time_us = T0 + PERIOD_NORMAL;
    leg_fiber->handler(leg_fiber);
    assert_uint_equal(CENTER_POINT_uS - 1, leg[HIP].current);
    assert_uint_equal(CENTER_POINT_uS - 1, servoGetWidth(leg[HIP].pin));
}

#define leg_test(f) cmocka_unit_test_setup_teardown(f, set_up_leg, tear_down_leg)

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_calibration_points_are_exact),
        cmocka_unit_test(test_plus_and_minus_45),
        cmocka_unit_test(test_whole_microsecond_angles_are_exact),
        cmocka_unit_test(test_every_degree_is_within_1us),
        cmocka_unit_test(test_default_is_symmetric_about_centre),
        cmocka_unit_test(test_out_of_range_angles_are_rejected),
        cmocka_unit_test(test_float_rounded_90_is_allowed),
        cmocka_unit_test(test_monotonic_in_angle),
        cmocka_unit_test(test_step_waits_for_a_full_period),
        cmocka_unit_test(test_step_moves_1us_up_towards_target),
        cmocka_unit_test(test_step_moves_1us_down_towards_target),
        cmocka_unit_test(test_step_moves_only_1us_when_late),
        cmocka_unit_test(test_step_period_depends_on_speed),
        cmocka_unit_test(test_sweep_times),
        cmocka_unit_test(test_full_speed_jumps_to_target),
        cmocka_unit_test(test_step_rejects_unknown_speed),
        cmocka_unit_test(test_step_reaches_target_and_stops),
        cmocka_unit_test(test_step_at_target_restarts_clock),
        cmocka_unit_test(test_step_leaves_pin_target_and_speed_alone),
        cmocka_unit_test(test_get_leg_fiber_sets_up_leg),
        cmocka_unit_test(test_get_leg_fiber_gives_each_leg_its_own_state),
        cmocka_unit_test(test_get_leg_fiber_rejects_bad_leg_numbers),
        leg_test(test_get_leg_fiber_attaches_servos),
        leg_test(test_move_leg_sets_servo_widths),
        leg_test(test_move_leg_passes_on_stepped_position),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
