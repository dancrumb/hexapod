#include <math.h>
#include <stdlib.h>

#include <cmocka.h>

#include "joints.h"

/* Angles are compared to within this many radians. */
#define EPSILON 1e-5F

/*
 * joints() returns a malloc'd JointAngles, which the caller frees:
 *  - knee: the thigh's angle up from horizontal
 *  - ankle: the shin's angle from the line of the thigh (negative bends it down)
 *
 * It prefers the shin bent down, and bends it up only when that's the one
 * way to keep both angles within the servos' ±π/2.
 */

/*
 * Thigh and shin: /\ configuration
 */
static void test_up_and_out(void **state)
{
    (void)state;
    JointAngles *angles = joints(sqrt(THIGH * THIGH + SHIN * SHIN), 0);
    assert_float_equal(M_PI_4, angles->knee, EPSILON);
    assert_float_equal(-M_PI_2, angles->ankle, EPSILON);
    free(angles);
}

/*
 * Thigh and shin: /| configuration
 */
static void test_up_and_down(void **state)
{
    (void)state;
    JointAngles *angles = joints(M_SQRT1_2 * THIGH, M_SQRT1_2 * THIGH - SHIN);
    assert_float_equal(M_PI_4, angles->knee, EPSILON);
    assert_float_equal(-M_PI_2 - M_PI_4, angles->ankle, EPSILON);
    free(angles);
}

/*
 * Thigh and shin: _   configuration
 *                  |
 */
static void test_flat_and_down(void **state)
{
    (void)state;
    JointAngles *angles = joints(THIGH, -SHIN);
    assert_float_equal(0.0F, angles->knee, EPSILON);
    assert_float_equal(-M_PI_2, angles->ankle, EPSILON);
    free(angles);
}

/*
 * Thigh and shin: ‾|  configuration (thigh straight up, shin pointing back),
 * reached by bending the shin up: bent down, the thigh would have to point
 * straight back (180°).
 */
static void test_behind_the_knee_bends_shin_up(void **state)
{
    (void)state;
    JointAngles *angles = joints(-THIGH, SHIN);
    assert_float_equal(M_PI_2, angles->knee, EPSILON);
    assert_float_equal(M_PI_2, angles->ankle, EPSILON);
    free(angles);
}

/*
 * Thigh and shin: |‾  configuration (thigh straight up, shin pointing out).
 * Bending the shin up also reaches this point (_| : thigh flat, shin
 * straight up), but down is preferred.
 */
static void test_shin_down_preferred_when_both_reachable(void **state)
{
    (void)state;
    JointAngles *angles = joints(THIGH, SHIN);
    assert_float_equal(M_PI_2, angles->knee, EPSILON);
    assert_float_equal(-M_PI_2, angles->ankle, EPSILON);
    free(angles);
}

/*
 * Thigh and shin: = configuration
 */
static void test_parallel_flat(void **state)
{
    (void)state;
    JointAngles *angles = joints(0, 0);
    assert_float_equal(0.0F, angles->knee, EPSILON);
    assert_float_equal(-M_PI, angles->ankle, EPSILON);
    free(angles);
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_flat_and_down),
        cmocka_unit_test(test_up_and_out),
        cmocka_unit_test(test_up_and_down),
        cmocka_unit_test(test_parallel_flat),
        cmocka_unit_test(test_behind_the_knee_bends_shin_up),
        cmocka_unit_test(test_shin_down_preferred_when_both_reachable),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
