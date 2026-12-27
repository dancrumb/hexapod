#include <math.h>
#include <stdint.h>
#include <stdlib.h>

#include <cmocka.h>

#include "pico/stdlib.h"
#include "pico/time.h"
#include "hardware/adc.h"
#include "errors.h"
#include "fibers/battery.h"

#define T0 1000000

#define LOW_CELL(n) ((uint32_t)(n) << ERROR_LOW_CELL_SHIFT)

static Fiber *fiber;

static int set_up(void **state)
{
    (void)state;
    host_time_us = T0;
    host_adc = (HostAdc){0};
    errorsInit();
    fiber = createBatteryFiber();
    return 0;
}

static int tear_down(void **state)
{
    (void)state;
    free(fiber->state);
    free(fiber);
    host_time_us = 0;
    return 0;
}

/* What the ADC reads for a tap, through its divider on the board (in kΩ) */
static uint16_t reading(double millivolts, double upper, double lower)
{
    return (uint16_t)lround(millivolts * lower / (upper + lower) / 3300.0 * 4096.0);
}

/* Sets the voltage of each balance tap from ground, in mV. S0 is the whole pack. */
static void set_taps(double s2, double s1, double s0)
{
    host_adc.readings[0] = reading(s0, 330, 100); // GP26, V_S0
    host_adc.readings[1] = reading(s1, 220, 120); // GP27, V_S1
    host_adc.readings[2] = reading(s2, 100, 240); // GP28, V_S2
}

/* Sets each cell's own voltage, in mV. Cell 1 is at the ground end. */
static void set_cells(double cell1, double cell2, double cell3)
{
    set_taps(cell1, cell1 + cell2, cell1 + cell2 + cell3);
}

/* Runs the fiber for a number of samples */
static void run_samples(int count)
{
    for (int i = 0; i < count; i++)
    {
        host_time_us += BATTERY_SAMPLE_INTERVAL_uS;
        assert_ptr_equal(fiber, fiber->handler(fiber));
    }
}

static void check(void)
{
    run_samples(BATTERY_SAMPLE_COUNT);
}

static void test_sets_up_the_adc(void **state)
{
    (void)state;
    assert_true(host_adc.initialised);
    assert_true(host_adc.pinReady[0]);
    assert_true(host_adc.pinReady[1]);
    assert_true(host_adc.pinReady[2]);
}

static void test_healthy_cells_are_not_an_error(void **state)
{
    (void)state;
    set_cells(4200, 4200, 4200);
    check();
    assert_uint_equal(0, errorsGet());

    set_cells(CELL_LOW_mV + 20, CELL_LOW_mV + 20, CELL_LOW_mV + 20);
    check();
    assert_uint_equal(0, errorsGet());
}

/* Each cell is found by its own voltage, whatever the ones around it are. */
static void test_each_low_cell_is_reported(void **state)
{
    (void)state;
    for (uint32_t low = 1; low <= 3; low++)
    {
        errorsInit();
        const double v = CELL_LOW_mV - 20;
        set_cells(low == 1 ? v : 4200, low == 2 ? v : 4200, low == 3 ? v : 4200);
        check();
        assert_uint_equal(LOW_CELL(low), errorsGet());
    }
}

/* Two bits can only name one cell, so it's the lowest. */
static void test_the_lowest_of_several_is_reported(void **state)
{
    (void)state;
    set_cells(3300, 3100, 3200);
    check();
    assert_uint_equal(LOW_CELL(2), errorsGet());

    // The bits are replaced, not added to: 2 then 1 mustn't make 3
    set_cells(3000, 3100, 3200);
    check();
    assert_uint_equal(LOW_CELL(1), errorsGet());
}

static void test_error_clears_only_once_recovered(void **state)
{
    (void)state;
    set_cells(4000, 4000, 3300);
    check();
    assert_uint_equal(LOW_CELL(3), errorsGet());

    set_cells(4000, 4000, CELL_RECOVERED_mV - 20);
    check();
    assert_uint_equal(LOW_CELL(3), errorsGet());

    set_cells(4000, 4000, CELL_RECOVERED_mV + 20);
    check();
    assert_uint_equal(0, errorsGet());
}

static void test_other_errors_are_left_alone(void **state)
{
    (void)state;
    errorSet(ERROR_EEPROM);
    set_cells(3300, 4000, 4000);
    check();
    assert_uint_equal(ERROR_EEPROM | LOW_CELL(1), errorsGet());

    set_cells(4000, 4000, 4000);
    check();
    assert_uint_equal(ERROR_EEPROM, errorsGet());
}

static void test_no_battery_is_not_an_error(void **state)
{
    (void)state;
    set_taps(0, 0, 0);
    check();
    assert_uint_equal(0, errorsGet());
}

/* A tap that reads nothing while others are live is a fault, not a missing battery. */
static void test_one_dead_tap_is_an_error(void **state)
{
    (void)state;
    set_taps(4000, 8000, 0);
    check();
    assert_uint_equal(LOW_CELL(3), errorsGet());
}

static void test_a_short_dip_is_averaged_out(void **state)
{
    (void)state;
    set_cells(3900, 3900, 3900);
    run_samples(BATTERY_SAMPLE_COUNT - 1);
    set_cells(3000, 3000, 3000);
    run_samples(1);
    assert_uint_equal(0, errorsGet());
}

static void test_only_samples_at_the_interval(void **state)
{
    (void)state;
    host_time_us = T0 + BATTERY_SAMPLE_INTERVAL_uS - 1;
    fiber->handler(fiber);
    assert_uint_equal(0, host_adc.reads);

    host_time_us++;
    fiber->handler(fiber);
    fiber->handler(fiber);
    assert_uint_equal(3, host_adc.reads);
}

#define battery_test(f) cmocka_unit_test_setup_teardown(f, set_up, tear_down)

int main(void)
{
    const struct CMUnitTest tests[] = {
        battery_test(test_sets_up_the_adc),
        battery_test(test_healthy_cells_are_not_an_error),
        battery_test(test_each_low_cell_is_reported),
        battery_test(test_the_lowest_of_several_is_reported),
        battery_test(test_error_clears_only_once_recovered),
        battery_test(test_other_errors_are_left_alone),
        battery_test(test_no_battery_is_not_an_error),
        battery_test(test_one_dead_tap_is_an_error),
        battery_test(test_a_short_dip_is_averaged_out),
        battery_test(test_only_samples_at_the_interval),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
