#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <cmocka.h>

#include "pico/stdlib.h"
#include "pico/time.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "eeprom.h"
#include "pins.h"

/*
 * The driver talks to the fake 24LC02B in stubs/i2c_host.c. Each test starts
 * with the chip erased (all 0xFF) and a 5 ms write cycle, as on the datasheet.
 */
#define WRITE_CYCLE_US 5000

static int set_up(void **state)
{
    (void)state;
    host_time_us = 0;
    host_eeprom = (HostEeprom){.present = true, .address = 0x51, .writeCycleUs = WRITE_CYCLE_US};
    memset(host_eeprom.memory, 0xFF, sizeof host_eeprom.memory);
    eepromInit();
    return 0;
}

static void fill_pattern(uint8_t *data, size_t length)
{
    for (size_t i = 0; i < length; i++)
    {
        data[i] = (uint8_t)(i * 7 + 3);
    }
}

static void assert_erased(size_t from, size_t to)
{
    for (size_t i = from; i < to; i++)
    {
        assert_uint_equal(0xFF, host_eeprom.memory[i]);
    }
}

static void test_init_sets_up_i2c1_on_the_eeprom_pins(void **state)
{
    (void)state;
    assert_uint_equal(400000, i2c1->baudrate);
    assert_int_equal(GPIO_FUNC_I2C, host_gpio[EEPROM_SDA].function);
    assert_int_equal(GPIO_FUNC_I2C, host_gpio[EEPROM_SCL].function);
}

/* 20 bytes from address 5 cover parts of four pages: 3, 8, 8 and 1 bytes. */
static void test_write_splits_at_page_boundaries(void **state)
{
    (void)state;
    uint8_t data[20];
    fill_pattern(data, sizeof data);

    assert_true(eepromWrite(5, data, sizeof data));

    assert_memory_equal(data, &host_eeprom.memory[5], sizeof data);
    assert_erased(0, 5);
    assert_erased(25, EEPROM_SIZE);
    assert_uint_equal(4, host_eeprom.pageWrites);
    // It waited for each page to be stored before it returned
    assert_true(host_time_us >= 4 * WRITE_CYCLE_US);
}

static void test_write_fills_the_whole_eeprom(void **state)
{
    (void)state;
    uint8_t data[EEPROM_SIZE];
    fill_pattern(data, sizeof data);

    assert_true(eepromWrite(0, data, sizeof data));

    assert_memory_equal(data, host_eeprom.memory, sizeof data);
    assert_uint_equal(EEPROM_SIZE / EEPROM_PAGE_SIZE, host_eeprom.pageWrites);
}

static void test_read_returns_what_is_stored(void **state)
{
    (void)state;
    fill_pattern(host_eeprom.memory, sizeof host_eeprom.memory);
    uint8_t data[EEPROM_SIZE];

    // Up to the last byte, and all of it
    assert_true(eepromRead(250, data, 6));
    assert_memory_equal(&host_eeprom.memory[250], data, 6);
    assert_true(eepromRead(0, data, sizeof data));
    assert_memory_equal(host_eeprom.memory, data, sizeof data);
}

static void test_read_gets_what_was_written(void **state)
{
    (void)state;
    uint8_t written[13];
    uint8_t read[sizeof written];
    fill_pattern(written, sizeof written);

    assert_true(eepromWrite(60, written, sizeof written));
    assert_true(eepromRead(60, read, sizeof read));

    assert_memory_equal(written, read, sizeof written);
}

/* Nothing to do, so nothing goes on the bus, even at the end of the EEPROM. */
static void test_zero_bytes_succeeds_without_using_the_bus(void **state)
{
    (void)state;
    uint8_t data[1] = {0};

    assert_true(eepromWrite(EEPROM_SIZE, data, 0));
    assert_true(eepromRead(EEPROM_SIZE, data, 0));
    assert_uint_equal(0, host_time_us);
}

static void test_bytes_outside_the_eeprom_fail_the_assert(void **state)
{
    (void)state;
    uint8_t data[8] = {0};

    expect_assert_failure(eepromWrite(250, data, 7));
    expect_assert_failure(eepromRead(250, data, 7));
    expect_assert_failure(eepromRead(EEPROM_SIZE + 1, data, 0));
    assert_uint_equal(0, host_eeprom.pageWrites);
}

static void test_no_chip_fails_the_read_and_the_write(void **state)
{
    (void)state;
    host_eeprom.present = false;
    uint8_t data[4] = {1, 2, 3, 4};

    assert_false(eepromWrite(0, data, sizeof data));
    assert_false(eepromRead(0, data, sizeof data));
    assert_uint_equal(0, host_eeprom.pageWrites);
}

/* The chip takes longer than the 10 ms allowed, so the write gives up after the first page. */
static void test_write_fails_if_the_chip_stays_busy(void **state)
{
    (void)state;
    host_eeprom.writeCycleUs = 20000;
    uint8_t data[2 * EEPROM_PAGE_SIZE];
    fill_pattern(data, sizeof data);

    assert_false(eepromWrite(0, data, sizeof data));

    assert_uint_equal(1, host_eeprom.pageWrites);
    assert_true(host_time_us >= 10000);
    assert_true(host_time_us < 20000);
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test_setup(test_init_sets_up_i2c1_on_the_eeprom_pins, set_up),
        cmocka_unit_test_setup(test_write_splits_at_page_boundaries, set_up),
        cmocka_unit_test_setup(test_write_fills_the_whole_eeprom, set_up),
        cmocka_unit_test_setup(test_read_returns_what_is_stored, set_up),
        cmocka_unit_test_setup(test_read_gets_what_was_written, set_up),
        cmocka_unit_test_setup(test_zero_bytes_succeeds_without_using_the_bus, set_up),
        cmocka_unit_test_setup(test_bytes_outside_the_eeprom_fail_the_assert, set_up),
        cmocka_unit_test_setup(test_no_chip_fails_the_read_and_the_write, set_up),
        cmocka_unit_test_setup(test_write_fails_if_the_chip_stays_busy, set_up),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
