#include <stdint.h>
#include <stdlib.h>

#include <cmocka.h>

#include "hardware/gpio.h"
#include "errors.h"
#include "pins.h"

#define ERROR_OTHER 0x80000000u

static int set_up(void **state)
{
    (void)state;
    // As if an earlier test left the LED on
    host_gpio[ERROR_LED] = (HostGpio){.level = true};
    errorsInit();
    return 0;
}

static void test_init_sets_up_the_led_off(void **state)
{
    (void)state;
    assert_true(host_gpio[ERROR_LED].initialised);
    assert_true(host_gpio[ERROR_LED].output);
    assert_false(host_gpio[ERROR_LED].level);
    assert_uint_equal(0, errorsGet());
}

static void test_eeprom_is_the_lowest_bit(void **state)
{
    (void)state;
    assert_uint_equal(1, ERROR_EEPROM);
}

static void test_an_error_turns_the_led_on(void **state)
{
    (void)state;
    errorSet(ERROR_EEPROM);

    assert_uint_equal(ERROR_EEPROM, errorsGet());
    assert_true(host_gpio[ERROR_LED].level);
}

static void test_the_led_stays_on_until_every_error_clears(void **state)
{
    (void)state;
    errorSet(ERROR_EEPROM);
    errorSet(ERROR_OTHER);

    errorClear(ERROR_EEPROM);
    assert_uint_equal(ERROR_OTHER, errorsGet());
    assert_true(host_gpio[ERROR_LED].level);

    errorClear(ERROR_OTHER);
    assert_uint_equal(0, errorsGet());
    assert_false(host_gpio[ERROR_LED].level);
}

static void test_init_clears_the_errors(void **state)
{
    (void)state;
    errorSet(ERROR_EEPROM);

    errorsInit();

    assert_uint_equal(0, errorsGet());
    assert_false(host_gpio[ERROR_LED].level);
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test_setup(test_init_sets_up_the_led_off, set_up),
        cmocka_unit_test(test_eeprom_is_the_lowest_bit),
        cmocka_unit_test_setup(test_an_error_turns_the_led_on, set_up),
        cmocka_unit_test_setup(test_the_led_stays_on_until_every_error_clears, set_up),
        cmocka_unit_test_setup(test_init_clears_the_errors, set_up),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
