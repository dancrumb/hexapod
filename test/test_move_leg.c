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
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
