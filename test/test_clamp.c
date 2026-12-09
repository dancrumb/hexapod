#include <stdint.h>
#include <stdlib.h>

#include <cmocka.h>

#include "utils/clamp.h"

/*
 * clamp16(min, max, val) and clamp8(min, max, val) return val limited to
 * min..max, inclusive. These tests assume min <= max.
 */

/* clamp16 */

static void test_clamp16_below_min_returns_min(void **state)
{
    (void)state;
    assert_uint_equal(1000, clamp16(1000, 2000, 999));
    assert_uint_equal(1000, clamp16(1000, 2000, 0));
}

static void test_clamp16_at_min_returns_min(void **state)
{
    (void)state;
    assert_uint_equal(1000, clamp16(1000, 2000, 1000));
}

static void test_clamp16_in_range_returns_val(void **state)
{
    (void)state;
    assert_uint_equal(1001, clamp16(1000, 2000, 1001));
    assert_uint_equal(1500, clamp16(1000, 2000, 1500));
    assert_uint_equal(1999, clamp16(1000, 2000, 1999));
}

static void test_clamp16_at_max_returns_max(void **state)
{
    (void)state;
    assert_uint_equal(2000, clamp16(1000, 2000, 2000));
}

static void test_clamp16_above_max_returns_max(void **state)
{
    (void)state;
    assert_uint_equal(2000, clamp16(1000, 2000, 2001));
    assert_uint_equal(2000, clamp16(1000, 2000, UINT16_MAX));
}

static void test_clamp16_full_range_returns_val(void **state)
{
    (void)state;
    assert_uint_equal(0, clamp16(0, UINT16_MAX, 0));
    assert_uint_equal(12345, clamp16(0, UINT16_MAX, 12345));
    assert_uint_equal(UINT16_MAX, clamp16(0, UINT16_MAX, UINT16_MAX));
}

static void test_clamp16_single_value_range(void **state)
{
    (void)state;
    assert_uint_equal(1500, clamp16(1500, 1500, 0));
    assert_uint_equal(1500, clamp16(1500, 1500, 1500));
    assert_uint_equal(1500, clamp16(1500, 1500, UINT16_MAX));
}

/* Every value in a small range: in-range values pass through, the rest stick to the nearest end. */
static void test_clamp16_every_value_near_the_range(void **state)
{
    (void)state;
    for (uint16_t val = 0; val <= 300; val++)
    {
        uint16_t expected = val < 100 ? 100 : val > 200 ? 200 : val;
        assert_uint_equal(expected, clamp16(100, 200, val));
    }
}

/* clamp8 */

static void test_clamp8_below_min_returns_min(void **state)
{
    (void)state;
    assert_uint_equal(10, clamp8(10, 200, 9));
    assert_uint_equal(10, clamp8(10, 200, 0));
}

static void test_clamp8_at_min_returns_min(void **state)
{
    (void)state;
    assert_uint_equal(10, clamp8(10, 200, 10));
}

static void test_clamp8_in_range_returns_val(void **state)
{
    (void)state;
    assert_uint_equal(11, clamp8(10, 200, 11));
    assert_uint_equal(100, clamp8(10, 200, 100));
    assert_uint_equal(199, clamp8(10, 200, 199));
}

static void test_clamp8_at_max_returns_max(void **state)
{
    (void)state;
    assert_uint_equal(200, clamp8(10, 200, 200));
}

static void test_clamp8_above_max_returns_max(void **state)
{
    (void)state;
    assert_uint_equal(200, clamp8(10, 200, 201));
    assert_uint_equal(200, clamp8(10, 200, UINT8_MAX));
}

static void test_clamp8_full_range_returns_val(void **state)
{
    (void)state;
    assert_uint_equal(0, clamp8(0, UINT8_MAX, 0));
    assert_uint_equal(123, clamp8(0, UINT8_MAX, 123));
    assert_uint_equal(UINT8_MAX, clamp8(0, UINT8_MAX, UINT8_MAX));
}

static void test_clamp8_single_value_range(void **state)
{
    (void)state;
    assert_uint_equal(42, clamp8(42, 42, 0));
    assert_uint_equal(42, clamp8(42, 42, 42));
    assert_uint_equal(42, clamp8(42, 42, UINT8_MAX));
}

/* Every possible uint8_t value. */
static void test_clamp8_every_value(void **state)
{
    (void)state;
    for (int val = 0; val <= UINT8_MAX; val++)
    {
        uint8_t expected = val < 10 ? 10 : val > 200 ? 200 : (uint8_t)val;
        assert_uint_equal(expected, clamp8(10, 200, (uint8_t)val));
    }
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_clamp16_below_min_returns_min),
        cmocka_unit_test(test_clamp16_at_min_returns_min),
        cmocka_unit_test(test_clamp16_in_range_returns_val),
        cmocka_unit_test(test_clamp16_at_max_returns_max),
        cmocka_unit_test(test_clamp16_above_max_returns_max),
        cmocka_unit_test(test_clamp16_full_range_returns_val),
        cmocka_unit_test(test_clamp16_single_value_range),
        cmocka_unit_test(test_clamp16_every_value_near_the_range),
        cmocka_unit_test(test_clamp8_below_min_returns_min),
        cmocka_unit_test(test_clamp8_at_min_returns_min),
        cmocka_unit_test(test_clamp8_in_range_returns_val),
        cmocka_unit_test(test_clamp8_at_max_returns_max),
        cmocka_unit_test(test_clamp8_above_max_returns_max),
        cmocka_unit_test(test_clamp8_full_range_returns_val),
        cmocka_unit_test(test_clamp8_single_value_range),
        cmocka_unit_test(test_clamp8_every_value),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
