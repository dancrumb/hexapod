#include <math.h>
#include <stdlib.h>

#include <cmocka.h>

#include "joints.h"

/* Angles are compared to within this many radians. */
#define EPSILON 1e-5F

/*
 * Thigh and shin: /\ configuration
 */
static void test_up_and_out(void **state)
{
    (void)state;
    float *angles = joints(sqrt(THIGH * THIGH + SHIN * SHIN), 0);
    assert_float_equal(M_PI_4, angles[0], EPSILON);
    assert_float_equal(-M_PI_2, angles[1], EPSILON);
    free(angles);
}

/*
 * Thigh and shin: /| configuration
 */
static void test_up_and_down(void **state)
{
    (void)state;
    float *angles = joints(M_SQRT1_2 * THIGH, M_SQRT1_2 * THIGH - SHIN);
    assert_float_equal(M_PI_4, angles[0], EPSILON);
    assert_float_equal(-M_PI_2 - M_PI_4, angles[1], EPSILON);
    free(angles);
}

/*
 * Thigh and shin: _   configuration
 *                  |
 */
static void test_flat_and_down(void **state)
{
    (void)state;
    float *angles = joints(THIGH, -SHIN);
    assert_float_equal(0.0F, angles[0], EPSILON);
    assert_float_equal(-M_PI_2, angles[1], EPSILON);
    free(angles);
}

/*
 * Thigh and shin: = configuration
 */
static void test_parallel_flat(void **state)
{
    (void)state;
    float *angles = joints(0, 0);
    assert_float_equal(0.0F, angles[0], EPSILON);
    assert_float_equal(-M_PI, angles[1], EPSILON);
    free(angles);
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_flat_and_down),
        cmocka_unit_test(test_up_and_out),
        cmocka_unit_test(test_up_and_down),
        cmocka_unit_test(test_parallel_flat),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
