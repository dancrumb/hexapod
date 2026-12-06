#include <math.h>
#include <stdint.h>
#include <stdlib.h>

#include <cmocka.h>

#include "pico/stdlib.h"
#include "fibers/move_leg.h"

/*
 * mapAngleToPulseWidth() maps -π/2..π/2 rad linearly onto 1000..2000 µs.
 * The result is a whole number of µs, so an angle whose exact pulse width is
 * fractional may come out up to 1 µs off.
 */
#define DEG(d) ((d) * M_PI / 180.0)

/* The exact (unrounded) pulse width for an angle in degrees. */
static double exact_pulse_width(int degrees)
{
    return 1500.0 + degrees * (500.0 / 90.0);
}

static void test_minus_90_is_1000us(void **state)
{
    (void)state;
    assert_uint_equal(1000, mapAngleToPulseWidth(-M_PI_2));
}

static void test_zero_is_1500us(void **state)
{
    (void)state;
    assert_uint_equal(1500, mapAngleToPulseWidth(0.0));
}

static void test_plus_90_is_2000us(void **state)
{
    (void)state;
    assert_uint_equal(2000, mapAngleToPulseWidth(M_PI_2));
}

static void test_plus_and_minus_45(void **state)
{
    (void)state;
    assert_uint_equal(1250, mapAngleToPulseWidth(-M_PI_4));
    assert_uint_equal(1750, mapAngleToPulseWidth(M_PI_4));
}

/* Angles that land on a whole number of µs must map exactly. */
static void test_whole_microsecond_angles_are_exact(void **state)
{
    (void)state;
    /* 9° is exactly 50 µs. */
    for (int degrees = -90; degrees <= 90; degrees += 9)
    {
        assert_uint_equal((uint16_t)exact_pulse_width(degrees), mapAngleToPulseWidth(DEG(degrees)));
    }
}

/* Every whole degree in range is within 1 µs of the exact linear value. */
static void test_every_degree_is_within_1us(void **state)
{
    (void)state;
    for (int degrees = -90; degrees <= 90; degrees++)
    {
        assert_double_equal(exact_pulse_width(degrees), mapAngleToPulseWidth(DEG(degrees)), 1.0);
    }
}

/* Equal and opposite angles sit equally far either side of 1500 µs (to within 1 µs). */
static void test_symmetric_about_center(void **state)
{
    (void)state;
    for (int degrees = 1; degrees <= 90; degrees++)
    {
        int above = mapAngleToPulseWidth(DEG(degrees)) - 1500;
        int below = 1500 - mapAngleToPulseWidth(DEG(-degrees));
        assert_true(abs(above - below) <= 1);
    }
}

/* A bigger angle never gives a shorter pulse. */
static void test_increases_with_angle(void **state)
{
    (void)state;
    uint16_t previous = mapAngleToPulseWidth(-M_PI_2);
    for (int i = 1; i <= 1800; i++)
    {
        uint16_t current = mapAngleToPulseWidth(-M_PI_2 + i * (M_PI / 1800));
        assert_true(current >= previous);
        previous = current;
    }
}

/*
 * stepJoint() moves a joint 1 µs towards its target once a full period for
 * its speed has passed since lastStep. The periods, in µs, for speeds 1-4:
 */
#define PERIOD_1 178571
#define PERIOD_2 89286
#define PERIOD_4 44643

/* An arbitrary time for the joint's last step. */
#define T0 1000000

static JointState joint(uint16_t current, uint16_t target, uint8_t speed)
{
    return (JointState){.pin = 7, .current = current, .target = target, .speed = speed, .lastStep = T0};
}

static void test_step_waits_for_a_full_period(void **state)
{
    (void)state;
    JointState j = joint(1500, 1600, 1);
    stepJoint(&j, T0 + PERIOD_1 - 1);
    assert_uint_equal(1500, j.current);
    assert_uint_equal(T0, j.lastStep);
}

static void test_step_moves_1us_up_towards_target(void **state)
{
    (void)state;
    JointState j = joint(1500, 1600, 1);
    stepJoint(&j, T0 + PERIOD_1);
    assert_uint_equal(1501, j.current);
    assert_uint_equal(T0 + PERIOD_1, j.lastStep);
}

static void test_step_moves_1us_down_towards_target(void **state)
{
    (void)state;
    JointState j = joint(1500, 1400, 1);
    stepJoint(&j, T0 + PERIOD_1);
    assert_uint_equal(1499, j.current);
    assert_uint_equal(T0 + PERIOD_1, j.lastStep);
}

/* However late the call, a joint moves at most 1 µs per call. */
static void test_step_moves_only_1us_when_late(void **state)
{
    (void)state;
    JointState j = joint(1500, 1600, 1);
    stepJoint(&j, T0 + 10 * PERIOD_1);
    assert_uint_equal(1501, j.current);
}

static void test_step_period_depends_on_speed(void **state)
{
    (void)state;
    JointState j = joint(1500, 1600, 2);
    stepJoint(&j, T0 + PERIOD_2 - 1);
    assert_uint_equal(1500, j.current);
    stepJoint(&j, T0 + PERIOD_2);
    assert_uint_equal(1501, j.current);

    j = joint(1500, 1600, 4);
    stepJoint(&j, T0 + PERIOD_4 - 1);
    assert_uint_equal(1500, j.current);
    stepJoint(&j, T0 + PERIOD_4);
    assert_uint_equal(1501, j.current);
}

/* Speed 0 steps as speed 1; speeds above 4 step as speed 4. */
static void test_step_clamps_speed(void **state)
{
    (void)state;
    JointState j = joint(1500, 1600, 0);
    stepJoint(&j, T0 + PERIOD_1 - 1);
    assert_uint_equal(1500, j.current);
    stepJoint(&j, T0 + PERIOD_1);
    assert_uint_equal(1501, j.current);

    j = joint(1500, 1600, 200);
    stepJoint(&j, T0 + PERIOD_4);
    assert_uint_equal(1501, j.current);
}

/* Repeated steps a period apart walk the joint to its target and stop there. */
static void test_step_reaches_target_and_stops(void **state)
{
    (void)state;
    JointState j = joint(1500, 1503, 4);
    absolute_time_t now = T0;
    for (int i = 0; i < 5; i++)
    {
        now += PERIOD_4;
        stepJoint(&j, now);
    }
    assert_uint_equal(1503, j.current);
}

/* At its target, a joint stays put but its step clock restarts. */
static void test_step_at_target_restarts_clock(void **state)
{
    (void)state;
    JointState j = joint(1500, 1500, 1);
    stepJoint(&j, T0 + 5 * PERIOD_1);
    assert_uint_equal(1500, j.current);
    assert_uint_equal(T0 + 5 * PERIOD_1, j.lastStep);

    /* A new target set now is first stepped towards one full period later. */
    j.target = 1600;
    stepJoint(&j, T0 + 6 * PERIOD_1 - 1);
    assert_uint_equal(1500, j.current);
    stepJoint(&j, T0 + 6 * PERIOD_1);
    assert_uint_equal(1501, j.current);
}

static void test_step_leaves_pin_target_and_speed_alone(void **state)
{
    (void)state;
    JointState j = joint(1500, 1600, 3);
    stepJoint(&j, T0 + PERIOD_1);
    assert_uint_equal(7, j.pin);
    assert_uint_equal(1600, j.target);
    assert_uint_equal(3, j.speed);
}

static void test_get_leg_fiber_sets_up_leg(void **state)
{
    (void)state;
    for (int legNumber = 0; legNumber < 6; legNumber++)
    {
        Fiber *fiber = getLegFiber(legNumber);
        assert_non_null(fiber);
        LegState *leg = fiber->state;
        assert_non_null(leg);

        assert_uint_equal(legNumber, leg->legNumber);
        assert_uint_equal(LEG_PINS[legNumber].hip, leg->joints[HIP].pin);
        assert_uint_equal(LEG_PINS[legNumber].knee, leg->joints[KNEE].pin);
        assert_uint_equal(LEG_PINS[legNumber].ankle, leg->joints[ANKLE].pin);
        for (int j = 0; j < JOINT_COUNT; j++)
        {
            assert_uint_equal(1500, leg->joints[j].current);
            assert_uint_equal(1500, leg->joints[j].target);
            assert_uint_equal(1, leg->joints[j].speed);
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

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_minus_90_is_1000us),
        cmocka_unit_test(test_zero_is_1500us),
        cmocka_unit_test(test_plus_90_is_2000us),
        cmocka_unit_test(test_plus_and_minus_45),
        cmocka_unit_test(test_whole_microsecond_angles_are_exact),
        cmocka_unit_test(test_every_degree_is_within_1us),
        cmocka_unit_test(test_symmetric_about_center),
        cmocka_unit_test(test_increases_with_angle),
        cmocka_unit_test(test_step_waits_for_a_full_period),
        cmocka_unit_test(test_step_moves_1us_up_towards_target),
        cmocka_unit_test(test_step_moves_1us_down_towards_target),
        cmocka_unit_test(test_step_moves_only_1us_when_late),
        cmocka_unit_test(test_step_period_depends_on_speed),
        cmocka_unit_test(test_step_clamps_speed),
        cmocka_unit_test(test_step_reaches_target_and_stops),
        cmocka_unit_test(test_step_at_target_restarts_clock),
        cmocka_unit_test(test_step_leaves_pin_target_and_speed_alone),
        cmocka_unit_test(test_get_leg_fiber_sets_up_leg),
        cmocka_unit_test(test_get_leg_fiber_gives_each_leg_its_own_state),
        cmocka_unit_test(test_get_leg_fiber_rejects_bad_leg_numbers),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
