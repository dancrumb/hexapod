#include <stdint.h>
#include <stdlib.h>

#include <cmocka.h>

#include "pico/stdlib.h"
#include "hardware/timer.h"
#include "servo_pulses.h"
#include "shift_register_host.h"

/*
 * Each test attaches three shift register outputs at different widths and
 * starts the pulses at T0, so the first cycle starts at T0 + CYCLE.
 */
#define T0 5000000
#define CYCLE 20000

#define PIN_A 2
#define PIN_B 9
#define PIN_C 17

#define A_PW 1000
#define B_PW 1500
#define C_PW 2000

/* An output that the tests never attach */
#define OTHER_PIN 20

static int set_up(void **state)
{
    (void)state;
    shiftRegisterInit();
    host_time_us = T0;
    servoAttach(PIN_A, A_PW);
    servoAttach(PIN_B, B_PW);
    servoAttach(PIN_C, C_PW);
    servoPulsesStart();
    return 0;
}

static int tear_down(void **state)
{
    (void)state;
    servoPulsesStop();
    host_time_us = 0;
    return 0;
}

/* Whether an output is high in the last frame written to the shift registers */
static bool is_high(unsigned int pin)
{
    return (host_shift_register.frame >> pin) & 1u;
}

/* The three test outputs that are high, as a bitmask: 1 for A, 2 for B, 4 for C */
static int high_pins(void)
{
    return (is_high(PIN_A) ? 1 : 0) | (is_high(PIN_B) ? 2 : 0) | (is_high(PIN_C) ? 4 : 0);
}

/* Fires the alarm at the given time (on time, or late) and returns the high pins */
static int fire_at(absolute_time_t time)
{
    assert_true(host_alarm_armed);
    assert_true(time >= host_alarm_target);
    host_time_us = time;
    host_alarm_armed = false;
    host_alarm_callback(0);
    return high_pins();
}

/* Fires the alarm when it's due and returns the high pins */
static int fire(void)
{
    return fire_at(host_alarm_target);
}

/* Attaching sets the width but leaves the shift registers alone, so the output stays low. */
static void test_attach_leaves_output_low(void **state)
{
    (void)state;
    assert_uint_equal(0, host_shift_register.writes);
    assert_uint_equal(0, host_shift_register.frame);
    assert_uint_equal(A_PW, servoGetWidth(PIN_A));
    assert_uint_equal(0, servoGetWidth(OTHER_PIN));
}

static void test_start_arms_alarm_for_first_cycle(void **state)
{
    (void)state;
    assert_true(host_alarm_claimed);
    assert_non_null(host_alarm_callback);
    assert_true(host_alarm_armed);
    assert_uint_equal(T0 + CYCLE, host_alarm_target);
    assert_int_equal(0, high_pins());
}

/* A cycle starts with one frame that raises every attached output, and only those. */
static void test_cycle_start_raises_every_pin(void **state)
{
    (void)state;
    assert_int_equal(1 | 2 | 4, fire());
    assert_uint_equal((1u << PIN_A) | (1u << PIN_B) | (1u << PIN_C), host_shift_register.frame);
    assert_uint_equal(1, host_shift_register.writes);
    assert_uint_equal(T0 + CYCLE + A_PW, host_alarm_target);
}

/* Each pin stays high for exactly its width, then the alarm waits for the next cycle. */
static void test_each_pulse_lasts_its_width(void **state)
{
    (void)state;
    const absolute_time_t start = T0 + CYCLE;
    fire();

    assert_int_equal(2 | 4, fire());
    assert_uint_equal(start + A_PW, host_time_us);

    assert_int_equal(4, fire());
    assert_uint_equal(start + B_PW, host_time_us);

    assert_int_equal(0, fire());
    assert_uint_equal(start + C_PW, host_time_us);

    assert_uint_equal(start + CYCLE, host_alarm_target);
}

static void test_next_cycle_raises_pins_again(void **state)
{
    (void)state;
    const absolute_time_t start = T0 + CYCLE;
    fire();
    fire();
    fire();
    fire();
    assert_int_equal(1 | 2 | 4, fire());
    assert_uint_equal(start + CYCLE, host_time_us);
    assert_uint_equal(start + CYCLE + A_PW, host_alarm_target);
}

/* Pins with the same width go low together, at one alarm. */
static void test_equal_widths_end_together(void **state)
{
    (void)state;
    servoSetWidth(PIN_B, A_PW);
    fire();
    assert_int_equal(4, fire());
    assert_uint_equal(T0 + CYCLE + C_PW, host_alarm_target);
}

/* Pulses ending less than a frame time after another go low in its frame. */
static void test_ends_within_a_frame_go_out_together(void **state)
{
    (void)state;
    const absolute_time_t start = T0 + CYCLE;
    servoSetWidth(PIN_B, A_PW + SHIFT_REGISTER_FRAME_uS - 1);
    fire();
    const unsigned int writes = host_shift_register.writes;
    assert_int_equal(4, fire());
    assert_uint_equal(start + A_PW, host_time_us);
    assert_uint_equal(writes + 1, host_shift_register.writes);
    assert_uint_equal(start + C_PW, host_alarm_target);
}

/* A pulse ending a whole frame time after another gets its own frame. */
static void test_ends_a_frame_apart_go_out_separately(void **state)
{
    (void)state;
    const absolute_time_t start = T0 + CYCLE;
    servoSetWidth(PIN_B, A_PW + SHIFT_REGISTER_FRAME_uS);
    fire();
    assert_int_equal(2 | 4, fire());
    assert_uint_equal(start + A_PW + SHIFT_REGISTER_FRAME_uS, host_alarm_target);
    assert_int_equal(4, fire());
}

/* A late alarm ends every pulse that is due by then, and no others, in one frame. */
static void test_late_alarm_ends_every_pulse_due(void **state)
{
    (void)state;
    const absolute_time_t start = T0 + CYCLE;
    fire();
    const unsigned int writes = host_shift_register.writes;
    assert_int_equal(4, fire_at(start + B_PW + 10));
    assert_uint_equal(writes + 1, host_shift_register.writes);
    assert_uint_equal(start + C_PW, host_alarm_target);
}

/* Pulses are timed from when the pins went high, so a late cycle start doesn't shorten them. */
static void test_late_cycle_start_keeps_full_widths(void **state)
{
    (void)state;
    const absolute_time_t rise = T0 + CYCLE + 50;
    fire_at(rise);
    assert_uint_equal(rise + A_PW, host_alarm_target);
}

/* A late cycle start doesn't push back the cycles after it. */
static void test_cycles_keep_a_fixed_rate(void **state)
{
    (void)state;
    const absolute_time_t start = T0 + CYCLE;
    fire_at(start + 50);
    fire();
    fire();
    fire();
    assert_uint_equal(start + CYCLE, host_alarm_target);
}

/* If a cycle starts more than a whole cycle late, cycles are counted again from then. */
static void test_very_late_cycle_restarts_from_now(void **state)
{
    (void)state;
    const absolute_time_t late = T0 + 2 * CYCLE + 7000;
    assert_int_equal(1 | 2 | 4, fire_at(late));
    fire();
    fire();
    fire();
    assert_uint_equal(late + CYCLE, host_alarm_target);
}

/* A new width takes effect from the next cycle, not in the middle of a pulse. */
static void test_width_change_applies_from_next_cycle(void **state)
{
    (void)state;
    const absolute_time_t start = T0 + CYCLE;
    fire();
    servoSetWidth(PIN_A, 1200);
    assert_int_equal(2 | 4, fire());
    assert_uint_equal(start + A_PW, host_time_us);

    fire();
    fire();
    fire();
    assert_uint_equal(start + CYCLE + 1200, host_alarm_target);
}

/* A pin attached while the pulses run gets pulses from the next cycle. */
static void test_attach_while_running(void **state)
{
    (void)state;
    fire();
    servoAttach(OTHER_PIN, 700);
    assert_false(is_high(OTHER_PIN));
    fire();
    fire();
    fire();
    fire();
    assert_true(is_high(OTHER_PIN));
    assert_uint_equal(T0 + 2 * CYCLE + 700, host_alarm_target);
}

/* An early or extra call (which the SDK can make) leaves the pulses alone. */
static void test_early_call_does_nothing(void **state)
{
    (void)state;
    const absolute_time_t start = T0 + CYCLE;
    fire();
    host_time_us = start + 10;
    host_alarm_callback(0);
    assert_int_equal(1 | 2 | 4, high_pins());
    assert_uint_equal(start + A_PW, host_alarm_target);
}

static void test_stop_lowers_pins_and_releases_alarm(void **state)
{
    (void)state;
    fire();
    servoPulsesStop();
    assert_int_equal(0, high_pins());
    assert_false(host_alarm_armed);
    assert_false(host_alarm_claimed);
    assert_uint_equal(0, servoGetWidth(PIN_A));
}

static void test_rejects_bad_pins_and_widths(void **state)
{
    (void)state;
    expect_assert_failure(servoAttach(SHIFT_REGISTER_BITS, 1500));
    expect_assert_failure(servoAttach(OTHER_PIN, SERVO_MIN_WIDTH_uS - 1));
    expect_assert_failure(servoAttach(OTHER_PIN, SERVO_MAX_WIDTH_uS + 1));
    expect_assert_failure(servoSetWidth(OTHER_PIN, 1500));
    expect_assert_failure(servoSetWidth(PIN_A, SERVO_MAX_WIDTH_uS + 1));
    expect_assert_failure(servoPulsesStart());
}

#define pulse_test(f) cmocka_unit_test_setup_teardown(f, set_up, tear_down)

int main(void)
{
    const struct CMUnitTest tests[] = {
        pulse_test(test_attach_leaves_output_low),
        pulse_test(test_start_arms_alarm_for_first_cycle),
        pulse_test(test_cycle_start_raises_every_pin),
        pulse_test(test_each_pulse_lasts_its_width),
        pulse_test(test_next_cycle_raises_pins_again),
        pulse_test(test_equal_widths_end_together),
        pulse_test(test_ends_within_a_frame_go_out_together),
        pulse_test(test_ends_a_frame_apart_go_out_separately),
        pulse_test(test_late_alarm_ends_every_pulse_due),
        pulse_test(test_late_cycle_start_keeps_full_widths),
        pulse_test(test_cycles_keep_a_fixed_rate),
        pulse_test(test_very_late_cycle_restarts_from_now),
        pulse_test(test_width_change_applies_from_next_cycle),
        pulse_test(test_attach_while_running),
        pulse_test(test_early_call_does_nothing),
        pulse_test(test_stop_lowers_pins_and_releases_alarm),
        pulse_test(test_rejects_bad_pins_and_widths),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
