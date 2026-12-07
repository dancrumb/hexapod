#include <math.h>
#include <stdint.h>
#include <stdlib.h>

#include <cmocka.h>

#include "pico/stdlib.h"
#include "hardware/gpio.h"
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
 * its speed has passed since lastStep. The periods, in µs:
 */
#define PERIOD_SLOW 8000
#define PERIOD_NORMAL 4000
#define PERIOD_FAST 2000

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

/* Normal sweeps the full 180° (1000 µs) in 4 s. */
static void test_normal_sweeps_180_degrees_in_4s(void **state)
{
    (void)state;
    JointState j = joint(1000, 2000, SPEED_NORMAL);
    absolute_time_t now = T0;
    while (j.current != j.target)
    {
        now += PERIOD_NORMAL;
        stepJoint(&j, now);
    }
    assert_uint_equal(T0 + 4000000, now);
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
            assert_uint_equal(SPEED_NORMAL, leg->joints[j].speed);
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
 * PWM. Each test sets up leg 0 at time PWM_T0, with its joints at three
 * different pulse widths, then moves the host clock to check the pins.
 */
#define PWM_T0 5000000
#define CYCLE 20000
#define HIP_PW 1000
#define KNEE_PW 1500
#define ANKLE_PW 2000

static Fiber *pwm_fiber;

static int set_up_pwm_leg(void **state)
{
    (void)state;
    host_time_us = PWM_T0;
    pwm_fiber = getLegFiber(0);
    LegState *leg = pwm_fiber->state;
    leg->joints[HIP].current = leg->joints[HIP].target = HIP_PW;
    leg->joints[KNEE].current = leg->joints[KNEE].target = KNEE_PW;
    leg->joints[ANKLE].current = leg->joints[ANKLE].target = ANKLE_PW;
    return 0;
}

static int tear_down_pwm_leg(void **state)
{
    (void)state;
    free(pwm_fiber);
    pwm_fiber = NULL;
    host_time_us = 0;
    return 0;
}

/* Runs servicePwm at the given time and returns a bitmask of high pins: 1 hip, 2 knee, 4 ankle. */
static int pwm_at(absolute_time_t time)
{
    host_time_us = time;
    assert_ptr_equal(pwm_fiber, servicePwm(pwm_fiber));
    return (host_gpio[LEG_PINS[0].hip].level ? 1 : 0) | (host_gpio[LEG_PINS[0].knee].level ? 2 : 0) |
           (host_gpio[LEG_PINS[0].ankle].level ? 4 : 0);
}

static void test_get_leg_fiber_makes_pins_low_outputs(void **state)
{
    (void)state;
    const uint8_t pins[] = {LEG_PINS[0].hip, LEG_PINS[0].knee, LEG_PINS[0].ankle};
    for (int i = 0; i < 3; i++)
    {
        assert_true(host_gpio[pins[i]].initialised);
        assert_true(host_gpio[pins[i]].output);
        assert_false(host_gpio[pins[i]].level);
    }
}

static void test_pwm_no_pulse_before_first_cycle(void **state)
{
    (void)state;
    assert_int_equal(0, pwm_at(PWM_T0));
    assert_int_equal(0, pwm_at(PWM_T0 + CYCLE - 1));
}

static void test_pwm_cycle_start_raises_every_pin(void **state)
{
    (void)state;
    assert_int_equal(1 | 2 | 4, pwm_at(PWM_T0 + CYCLE));
    assert_uint_equal(PWM_T0 + CYCLE, ((LegState *)pwm_fiber->state)->pwmClock);
}

/* Each pin stays high for exactly its joint's pulse width. */
static void test_pwm_each_pulse_lasts_its_width(void **state)
{
    (void)state;
    const absolute_time_t start = PWM_T0 + CYCLE;
    assert_int_equal(1 | 2 | 4, pwm_at(start));
    assert_int_equal(1 | 2 | 4, pwm_at(start + HIP_PW - 1));
    assert_int_equal(2 | 4, pwm_at(start + HIP_PW));
    assert_int_equal(2 | 4, pwm_at(start + KNEE_PW - 1));
    assert_int_equal(4, pwm_at(start + KNEE_PW));
    assert_int_equal(4, pwm_at(start + ANKLE_PW - 1));
    assert_int_equal(0, pwm_at(start + ANKLE_PW));
    assert_int_equal(0, pwm_at(start + CYCLE - 1));
}

static void test_pwm_next_cycle_raises_pins_again(void **state)
{
    (void)state;
    const absolute_time_t start = PWM_T0 + CYCLE;
    pwm_at(start);
    assert_int_equal(0, pwm_at(start + ANKLE_PW));
    assert_int_equal(1 | 2 | 4, pwm_at(start + CYCLE));
    assert_int_equal(2 | 4, pwm_at(start + CYCLE + HIP_PW));
}

/* A pulse that ends between two runs ends at the next run, so it runs long. */
static void test_pwm_late_run_ends_pulse_late(void **state)
{
    (void)state;
    const absolute_time_t start = PWM_T0 + CYCLE;
    pwm_at(start);
    assert_int_equal(0, pwm_at(start + ANKLE_PW + 300));
}

/* If a run is late for the next cycle, the new cycle starts at that run. */
static void test_pwm_late_cycle_restarts_from_now(void **state)
{
    (void)state;
    const absolute_time_t late = PWM_T0 + CYCLE + 7000;
    assert_int_equal(1 | 2 | 4, pwm_at(late));
    assert_uint_equal(late, ((LegState *)pwm_fiber->state)->pwmClock);
    assert_int_equal(2 | 4, pwm_at(late + HIP_PW));
}

/* A joint that moves changes the width of the next pulses. */
static void test_pwm_follows_joint_position(void **state)
{
    (void)state;
    const absolute_time_t start = PWM_T0 + CYCLE;
    ((LegState *)pwm_fiber->state)->joints[HIP].current = 1200;
    pwm_at(start);
    assert_true(pwm_at(start + 1199) & 1);
    assert_false(pwm_at(start + 1200) & 1);
}

/* The leg fiber's handler, moveLeg, drives the pulses too. */
static void test_move_leg_drives_pwm(void **state)
{
    (void)state;
    host_time_us = PWM_T0 + CYCLE;
    assert_ptr_equal(pwm_fiber, pwm_fiber->handler(pwm_fiber));
    assert_true(host_gpio[LEG_PINS[0].hip].level);
    assert_true(host_gpio[LEG_PINS[0].knee].level);
    assert_true(host_gpio[LEG_PINS[0].ankle].level);
}

#define pwm_test(f) cmocka_unit_test_setup_teardown(f, set_up_pwm_leg, tear_down_pwm_leg)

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
        cmocka_unit_test(test_normal_sweeps_180_degrees_in_4s),
        cmocka_unit_test(test_full_speed_jumps_to_target),
        cmocka_unit_test(test_step_rejects_unknown_speed),
        cmocka_unit_test(test_step_reaches_target_and_stops),
        cmocka_unit_test(test_step_at_target_restarts_clock),
        cmocka_unit_test(test_step_leaves_pin_target_and_speed_alone),
        cmocka_unit_test(test_get_leg_fiber_sets_up_leg),
        cmocka_unit_test(test_get_leg_fiber_gives_each_leg_its_own_state),
        cmocka_unit_test(test_get_leg_fiber_rejects_bad_leg_numbers),
        pwm_test(test_get_leg_fiber_makes_pins_low_outputs),
        pwm_test(test_pwm_no_pulse_before_first_cycle),
        pwm_test(test_pwm_cycle_start_raises_every_pin),
        pwm_test(test_pwm_each_pulse_lasts_its_width),
        pwm_test(test_pwm_next_cycle_raises_pins_again),
        pwm_test(test_pwm_late_run_ends_pulse_late),
        pwm_test(test_pwm_late_cycle_restarts_from_now),
        pwm_test(test_pwm_follows_joint_position),
        pwm_test(test_move_leg_drives_pwm),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
