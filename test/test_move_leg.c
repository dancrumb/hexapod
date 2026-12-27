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

/* A leg with the default calibration on every joint */
static const ServoCalibration DEFAULT_LEG[JOINT_COUNT] = {DEFAULT, DEFAULT, DEFAULT};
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
 * stepJoint() moves a joint 1 µs towards its target once a full period has
 * passed since lastStep. Each half of a joint's range (centre to end) is
 * 90°, so the period is half the speed's 180° sweep time divided by the µs
 * in that half, rounded to the nearest µs. PERIOD_* are for the DEFAULT
 * calibration, whose halves are both 500 µs.
 */
#define PERIOD_FOR(sweep_us, half_us) (((sweep_us) / 2 + (half_us) / 2) / (half_us))
#define DEFAULT_HALF_uS (CENTER_POINT_uS - MINUS90_uS)
#define PERIOD_SLOW PERIOD_FOR(8000000, DEFAULT_HALF_uS)
#define PERIOD_NORMAL PERIOD_FOR(4000000, DEFAULT_HALF_uS)
#define PERIOD_FAST PERIOD_FOR(2000000, DEFAULT_HALF_uS)

/* An arbitrary time for the joint's last step. */
#define T0 1000000

static JointState calibrated_joint(const ServoCalibration *cal, uint16_t current, uint16_t target, JointSpeed speed)
{
    return (JointState){
        .pin = 7, .current = current, .target = target, .calibration = *cal, .speed = speed, .lastStep = T0};
}

static JointState joint(uint16_t current, uint16_t target, JointSpeed speed)
{
    return calibrated_joint(&DEFAULT, current, target, speed);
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

/*
 * Returns how long, in µs, a joint with the given calibration takes to move
 * from one width to another, calling stepJoint() every µs
 */
static int64_t move_time(const ServoCalibration *cal, uint16_t from, uint16_t to, JointSpeed speed)
{
    JointState j = calibrated_joint(cal, from, to, speed);
    absolute_time_t now = T0;
    while (j.current != j.target)
    {
        now++;
        stepJoint(&j, now);
    }
    return (int64_t)(now - T0);
}

/* The full 180° takes 8 s, 4 s or 2 s, to within 1 ms, whatever the calibration. */
static void test_sweep_times(void **state)
{
    (void)state;
    const JointSpeed speeds[] = {SPEED_SLOW, SPEED_NORMAL, SPEED_FAST};
    const int64_t sweeps[] = {8000000, 4000000, 2000000};
    for (size_t i = 0; i < CALIBRATION_COUNT; i++)
    {
        const ServoCalibration *cal = CALIBRATIONS[i];
        for (int s = 0; s < 3; s++)
        {
            const int64_t t = move_time(cal, cal->minus90_uS, cal->plus90_uS, speeds[s]);
            assert_int_in_range(t, sweeps[s] - 1000, sweeps[s] + 1000);
        }
    }
}

/* Each 90° half of the range takes half the sweep, even when the halves are different widths. */
static void test_each_half_takes_half_the_sweep(void **state)
{
    (void)state;
    for (size_t i = 0; i < CALIBRATION_COUNT; i++)
    {
        const ServoCalibration *cal = CALIBRATIONS[i];
        assert_int_in_range(move_time(cal, cal->minus90_uS, cal->center_uS, SPEED_FAST), 1000000 - 1000, 1000000 + 1000);
        assert_int_in_range(move_time(cal, cal->center_uS, cal->plus90_uS, SPEED_FAST), 1000000 - 1000, 1000000 + 1000);
    }
}

/*
 * A joint steps at the rate for the half it's in. UNEVEN's lower half is
 * 800 µs and its upper half 900 µs; from the centre, the half it's heading
 * into counts.
 */
static void test_step_period_follows_calibration(void **state)
{
    (void)state;
    const struct
    {
        uint16_t current;
        uint16_t target;
        uint32_t period;
    } cases[] = {
        {1000, 1100, PERIOD_FOR(4000000, 800)},
        {1000, 900, PERIOD_FOR(4000000, 800)},
        {2000, 2100, PERIOD_FOR(4000000, 900)},
        {2000, 1900, PERIOD_FOR(4000000, 900)},
        {1400, 1300, PERIOD_FOR(4000000, 800)},
        {1400, 1500, PERIOD_FOR(4000000, 900)},
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
    {
        JointState j = calibrated_joint(&UNEVEN, cases[i].current, cases[i].target, SPEED_NORMAL);
        stepJoint(&j, T0 + cases[i].period - 1);
        assert_uint_equal(cases[i].current, j.current);
        stepJoint(&j, T0 + cases[i].period);
        assert_uint_not_equal(cases[i].current, j.current);
    }
}

/* A calibration without an end on each side of its centre can't give a period. */
static void test_step_rejects_bad_calibration(void **state)
{
    (void)state;
    const ServoCalibration noUpperHalf = {.minus90_uS = 500, .center_uS = 1500, .plus90_uS = 1500};
    JointState j = calibrated_joint(&noUpperHalf, 1500, 1600, SPEED_NORMAL);
    expect_assert_failure(stepJoint(&j, T0 + PERIOD_NORMAL));

    const ServoCalibration bothBelow = {.minus90_uS = 500, .center_uS = 1500, .plus90_uS = 1000};
    j = calibrated_joint(&bothBelow, 1600, 1700, SPEED_NORMAL);
    expect_assert_failure(stepJoint(&j, T0 + PERIOD_NORMAL));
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
        Fiber *fiber = getLegFiber(legNumber, DEFAULT_LEG);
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
    Fiber *first = getLegFiber(0, DEFAULT_LEG);
    Fiber *second = getLegFiber(1, DEFAULT_LEG);
    assert_ptr_not_equal(first->state, second->state);
    free(first);
    free(second);
}

/* Each joint gets its own calibration, and starts at its calibrated centre. */
static void test_get_leg_fiber_uses_the_calibrations(void **state)
{
    (void)state;
    const ServoCalibration calibrations[JOINT_COUNT] = {DEFAULT, UNEVEN, REVERSED};
    Fiber *fiber = getLegFiber(2, calibrations);
    JointState *leg = fiber->state;

    for (int j = 0; j < JOINT_COUNT; j++)
    {
        assert_memory_equal(&calibrations[j], &leg[j].calibration, sizeof(ServoCalibration));
        assert_uint_equal(calibrations[j].center_uS, leg[j].current);
        assert_uint_equal(calibrations[j].center_uS, leg[j].target);
    }

    free(fiber);
}

static void test_get_leg_fiber_rejects_bad_leg_numbers(void **state)
{
    (void)state;
    expect_assert_failure(getLegFiber(-1, DEFAULT_LEG));
    expect_assert_failure(getLegFiber(6, DEFAULT_LEG));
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
    leg_fiber = getLegFiber(0, DEFAULT_LEG);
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

/* Leg 0's servos start at the centre position, the first time its fiber runs. */
static void test_first_leg_starts_straight_away(void **state)
{
    (void)state;
    assert_uint_equal(0, servoGetWidth(0));
    leg_fiber->handler(leg_fiber);
    // Leg 0's hip, knee and ankle are on Q0, Q1 and Q2
    for (int pin = 0; pin < 3; pin++)
    {
        assert_uint_equal(CENTER_POINT_uS, servoGetWidth(pin));
    }
}

/* Each leg's servos get no pulses until its turn, one interval after the leg before. */
static void test_legs_start_one_at_a_time(void **state)
{
    (void)state;
    Fiber *fibers[6];
    for (int leg = 0; leg < 6; leg++)
    {
        fibers[leg] = getLegFiber(leg, DEFAULT_LEG);
    }

    for (int started = 0; started < 6; started++)
    {
        const absolute_time_t start = T0 + (absolute_time_t)started * LEG_START_INTERVAL_uS;
        for (int due = 0; due <= 1; due++)
        {
            // Just before this leg's turn, then at it
            if (started == 0 && !due)
            {
                continue;
            }
            host_time_us = due ? start : start - 1;
            for (int leg = 0; leg < 6; leg++)
            {
                assert_ptr_equal(fibers[leg], fibers[leg]->handler(fibers[leg]));
            }
            for (int pin = 0; pin < 6 * JOINT_COUNT; pin++)
            {
                const bool on = pin / JOINT_COUNT < started + due;
                assert_uint_equal(on ? CENTER_POINT_uS : 0, servoGetWidth(pin));
            }
        }
    }

    for (int leg = 0; leg < 6; leg++)
    {
        free(fibers[leg]);
    }
}

/* A target set before a leg starts is only stepped towards once it has. */
static void test_target_set_before_start_waits(void **state)
{
    (void)state;
    Fiber *fiber = getLegFiber(1, DEFAULT_LEG);
    JointState *leg = fiber->state;
    leg[HIP].target = PLUS90_uS;

    host_time_us = T0 + LEG_START_INTERVAL_uS - 1;
    fiber->handler(fiber);
    assert_uint_equal(CENTER_POINT_uS, leg[HIP].current);

    host_time_us = T0 + LEG_START_INTERVAL_uS;
    fiber->handler(fiber);
    assert_uint_equal(CENTER_POINT_uS, servoGetWidth(leg[HIP].pin));

    host_time_us += PERIOD_NORMAL;
    fiber->handler(fiber);
    assert_uint_equal(CENTER_POINT_uS + 1, servoGetWidth(leg[HIP].pin));
    free(fiber);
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
    leg_fiber->handler(leg_fiber); // starts the servos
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
        cmocka_unit_test(test_each_half_takes_half_the_sweep),
        cmocka_unit_test(test_step_period_follows_calibration),
        cmocka_unit_test(test_step_rejects_bad_calibration),
        cmocka_unit_test(test_full_speed_jumps_to_target),
        cmocka_unit_test(test_step_rejects_unknown_speed),
        cmocka_unit_test(test_step_reaches_target_and_stops),
        cmocka_unit_test(test_step_at_target_restarts_clock),
        cmocka_unit_test(test_step_leaves_pin_target_and_speed_alone),
        cmocka_unit_test(test_get_leg_fiber_sets_up_leg),
        cmocka_unit_test(test_get_leg_fiber_gives_each_leg_its_own_state),
        cmocka_unit_test(test_get_leg_fiber_uses_the_calibrations),
        cmocka_unit_test(test_get_leg_fiber_rejects_bad_leg_numbers),
        leg_test(test_first_leg_starts_straight_away),
        leg_test(test_legs_start_one_at_a_time),
        leg_test(test_target_set_before_start_waits),
        leg_test(test_move_leg_sets_servo_widths),
        leg_test(test_move_leg_passes_on_stepped_position),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
