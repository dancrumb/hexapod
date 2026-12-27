#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <cmocka.h>

#include "pico/stdlib.h"
#include "pico/time.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "eeprom.h"
#include "errors.h"
#include "pins.h"
#include "servo_config.h"

/*
 * servoConfigLoad() talks to the fake 24LC02B in stubs/i2c_host.c. Each test
 * starts with the chip erased (all 0xFF), as it comes from the factory.
 */
static int set_up(void **state)
{
    (void)state;
    host_time_us = 0;
    host_eeprom = (HostEeprom){.present = true, .address = 0x51, .writeCycleUs = 5000};
    memset(host_eeprom.memory, 0xFF, sizeof host_eeprom.memory);
    eepromInit();
    errorsInit();
    return 0;
}

/* Every servo's calibration, each one different, so a mix-up shows */
static void fill_config(ServoConfig config)
{
    for (size_t leg = 0; leg < 6; leg++)
    {
        for (size_t joint = 0; joint < JOINT_COUNT; joint++)
        {
            const uint16_t servo = (uint16_t)(leg * JOINT_COUNT + joint);
            config[leg][joint] = (ServoCalibration){
                .minus90_uS = 500 + servo,
                .center_uS = 1500 + servo,
                .plus90_uS = 2500 - servo,
            };
        }
    }
}

/* Puts a block in the EEPROM with the right header and checksum */
static void save(const ServoConfig config)
{
    const uint16_t checksum = servoConfigChecksum(config);
    host_eeprom.memory[0] = 0x5A;
    host_eeprom.memory[1] = 0x5A;
    memcpy(&host_eeprom.memory[2], config, sizeof(ServoConfig));
    memcpy(&host_eeprom.memory[2 + sizeof(ServoConfig)], &checksum, sizeof checksum);
}

static void assert_defaults(const ServoConfig config)
{
    for (int leg = 0; leg < 6; leg++)
    {
        for (int joint = 0; joint < JOINT_COUNT; joint++)
        {
            assert_uint_equal(MINUS90_uS, config[leg][joint].minus90_uS);
            assert_uint_equal(CENTER_POINT_uS, config[leg][joint].center_uS);
            assert_uint_equal(PLUS90_uS, config[leg][joint].plus90_uS);
        }
    }
}

static void assert_no_errors(void)
{
    assert_uint_equal(0, errorsGet());
    assert_false(host_gpio[ERROR_LED].level);
}

static void assert_eeprom_error(void)
{
    assert_uint_equal(ERROR_EEPROM, errorsGet());
    assert_true(host_gpio[ERROR_LED].level);
}

/* A 2-byte header, 6 legs × 3 joints × 3 widths of 2 bytes, then a 2-byte checksum */
static void test_the_block_is_112_bytes(void **state)
{
    (void)state;
    assert_uint_equal(2 + 6 * 3 * 3 * 2 + 2, SERVO_CONFIG_BLOCK_SIZE);
}

static void test_load_reads_the_saved_config(void **state)
{
    (void)state;
    ServoConfig saved;
    fill_config(saved);
    save(saved);

    ServoConfig loaded;
    assert_true(servoConfigLoad(loaded));

    assert_memory_equal(saved, loaded, sizeof(ServoConfig));
    assert_uint_equal(0, host_eeprom.pageWrites);
    assert_no_errors();
}

/* Each value is two bytes, low byte first, after the 0x5A5A header */
static void test_the_saved_layout(void **state)
{
    (void)state;
    ServoConfig config;
    fill_config(config);
    config[5][ANKLE] = (ServoCalibration){.minus90_uS = 1000, .center_uS = 1600, .plus90_uS = 2000};
    assert_true(servoConfigSave(config));

    // The header, then leg 0's hip: 500, 1500, 2500
    const uint8_t start[] = {0x5A, 0x5A, 0xF4, 0x01, 0xDC, 0x05, 0xC4, 0x09};
    assert_memory_equal(start, host_eeprom.memory, sizeof start);
    // Leg 5's ankle, the last servo: 1000, 1600, 2000
    const uint8_t ankle[] = {0xE8, 0x03, 0x40, 0x06, 0xD0, 0x07};
    assert_memory_equal(ankle, &host_eeprom.memory[SERVO_CONFIG_BLOCK_SIZE - 2 - sizeof ankle], sizeof ankle);
    // Then the checksum
    const uint16_t checksum = servoConfigChecksum(config);
    assert_uint_equal(checksum & 0xFF, host_eeprom.memory[SERVO_CONFIG_BLOCK_SIZE - 2]);
    assert_uint_equal(checksum >> 8, host_eeprom.memory[SERVO_CONFIG_BLOCK_SIZE - 1]);
}

/* Loads what's in the EEPROM, and checks that it's rejected but left alone */
static void check_damaged(void)
{
    uint8_t before[sizeof host_eeprom.memory];
    memcpy(before, host_eeprom.memory, sizeof before);
    errorsInit();

    ServoConfig loaded;
    assert_true(servoConfigLoad(loaded));

    assert_defaults(loaded);
    assert_uint_equal(ERROR_CALIBRATION, errorsGet());
    assert_true(host_gpio[ERROR_LED].level);
    assert_memory_equal(before, host_eeprom.memory, sizeof before);
}

/* Any one wrong bit after the header is caught, even if the widths look right */
static void test_any_wrong_bit_is_damage(void **state)
{
    (void)state;
    ServoConfig saved;
    fill_config(saved);
    save(saved);

    for (size_t byte = 2; byte < SERVO_CONFIG_BLOCK_SIZE; byte++)
    {
        for (int bit = 0; bit < 8; bit++)
        {
            host_eeprom.memory[byte] ^= (uint8_t)(1u << bit);
            check_damaged();
            host_eeprom.memory[byte] ^= (uint8_t)(1u << bit);
        }
    }
}

/* Widths the servos can't use are rejected, even with the right checksum */
static void test_unusable_widths_are_damage(void **state)
{
    (void)state;
    const ServoCalibration unusable[] = {
        {.minus90_uS = 499, .center_uS = 1500, .plus90_uS = 2500},
        {.minus90_uS = 500, .center_uS = 1500, .plus90_uS = 2501},
        {.minus90_uS = 2501, .center_uS = 1500, .plus90_uS = 500},
        {.minus90_uS = 1500, .center_uS = 1500, .plus90_uS = 2500},
        {.minus90_uS = 500, .center_uS = 1500, .plus90_uS = 1500},
        {.minus90_uS = 500, .center_uS = 1500, .plus90_uS = 1000},
        {.minus90_uS = 0, .center_uS = 0, .plus90_uS = 0},
    };
    for (size_t i = 0; i < sizeof unusable / sizeof unusable[0]; i++)
    {
        ServoConfig config;
        fill_config(config);
        config[5][ANKLE] = unusable[i];
        save(config);
        check_damaged();
    }
}

static void test_a_reversed_servo_is_valid(void **state)
{
    (void)state;
    ServoConfig saved;
    fill_config(saved);
    saved[2][KNEE] = (ServoCalibration){.minus90_uS = 2500, .center_uS = 1400, .plus90_uS = 500};
    save(saved);

    ServoConfig loaded;
    assert_true(servoConfigLoad(loaded));
    assert_memory_equal(saved, loaded, sizeof(ServoConfig));
    assert_no_errors();
}

static void test_saving_clears_the_damage(void **state)
{
    (void)state;
    ServoConfig config;
    fill_config(config);
    save(config);
    host_eeprom.memory[2] ^= 1;
    check_damaged();

    assert_true(servoConfigSave(config));
    assert_no_errors();
    ServoConfig loaded;
    assert_true(servoConfigLoad(loaded));
    assert_memory_equal(config, loaded, sizeof(ServoConfig));
    assert_no_errors();
}

/*
 * Saves the defaults to an EEPROM filled with fill, and checks that the
 * caller is told to reset and that the defaults load after it does
 */
static void check_unsaved_eeprom_gets_the_defaults(uint8_t fill)
{
    memset(host_eeprom.memory, fill, sizeof host_eeprom.memory);

    ServoConfig loaded;
    assert_false(servoConfigLoad(loaded));

    assert_uint_equal(0x5A, host_eeprom.memory[0]);
    assert_uint_equal(0x5A, host_eeprom.memory[1]);
    ServoConfig saved;
    memcpy(saved, &host_eeprom.memory[2], sizeof saved);
    assert_defaults(saved);
    // Past the block, the EEPROM is left as it was
    assert_uint_equal(fill, host_eeprom.memory[SERVO_CONFIG_BLOCK_SIZE]);
    assert_no_errors();

    // After the reset, the defaults load
    ServoConfig reloaded;
    assert_true(servoConfigLoad(reloaded));
    assert_defaults(reloaded);
}

static void test_an_all_zero_eeprom_gets_the_defaults(void **state)
{
    (void)state;
    check_unsaved_eeprom_gets_the_defaults(0x00);
}

static void test_an_all_ff_eeprom_gets_the_defaults(void **state)
{
    (void)state;
    check_unsaved_eeprom_gets_the_defaults(0xFF);
}

/* Calibrations without the header weren't saved by servoConfigLoad(), so they're replaced */
static void test_a_wrong_header_gets_the_defaults(void **state)
{
    (void)state;
    ServoConfig other;
    fill_config(other);
    save(other);
    host_eeprom.memory[1] = 0x5B;

    ServoConfig loaded;
    assert_false(servoConfigLoad(loaded));

    assert_uint_equal(0x5A, host_eeprom.memory[1]);
    ServoConfig saved;
    memcpy(saved, &host_eeprom.memory[2], sizeof saved);
    assert_defaults(saved);
}

static void test_no_eeprom_sets_the_error_and_uses_the_defaults(void **state)
{
    (void)state;
    host_eeprom.present = false;

    ServoConfig loaded;
    assert_true(servoConfigLoad(loaded));

    assert_defaults(loaded);
    assert_eeprom_error();
}

/* The defaults can't be saved: the chip never finishes a write cycle */
static void test_a_failed_save_sets_the_error_and_uses_the_defaults(void **state)
{
    (void)state;
    host_eeprom.writeCycleUs = 20000;

    ServoConfig loaded;
    assert_true(servoConfigLoad(loaded));

    assert_defaults(loaded);
    assert_eeprom_error();
}

/* servoConfigSave() writes the header and the calibrations, as load expects */
static void test_save_writes_what_load_reads(void **state)
{
    (void)state;
    ServoConfig saved;
    fill_config(saved);
    assert_true(servoConfigSave(saved));

    assert_uint_equal(0x5A, host_eeprom.memory[0]);
    assert_uint_equal(0x5A, host_eeprom.memory[1]);
    assert_memory_equal(saved, &host_eeprom.memory[2], sizeof(ServoConfig));
    assert_uint_equal(0xFF, host_eeprom.memory[SERVO_CONFIG_BLOCK_SIZE]);

    ServoConfig loaded;
    assert_true(servoConfigLoad(loaded));
    assert_memory_equal(saved, loaded, sizeof(ServoConfig));
    assert_no_errors();
}

static void test_save_without_eeprom_sets_the_error(void **state)
{
    (void)state;
    host_eeprom.present = false;

    ServoConfig saved;
    fill_config(saved);
    assert_false(servoConfigSave(saved));
    assert_eeprom_error();
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_the_block_is_112_bytes),
        cmocka_unit_test_setup(test_load_reads_the_saved_config, set_up),
        cmocka_unit_test_setup(test_the_saved_layout, set_up),
        cmocka_unit_test_setup(test_any_wrong_bit_is_damage, set_up),
        cmocka_unit_test_setup(test_unusable_widths_are_damage, set_up),
        cmocka_unit_test_setup(test_a_reversed_servo_is_valid, set_up),
        cmocka_unit_test_setup(test_saving_clears_the_damage, set_up),
        cmocka_unit_test_setup(test_an_all_zero_eeprom_gets_the_defaults, set_up),
        cmocka_unit_test_setup(test_an_all_ff_eeprom_gets_the_defaults, set_up),
        cmocka_unit_test_setup(test_a_wrong_header_gets_the_defaults, set_up),
        cmocka_unit_test_setup(test_no_eeprom_sets_the_error_and_uses_the_defaults, set_up),
        cmocka_unit_test_setup(test_a_failed_save_sets_the_error_and_uses_the_defaults, set_up),
        cmocka_unit_test_setup(test_save_writes_what_load_reads, set_up),
        cmocka_unit_test_setup(test_save_without_eeprom_sets_the_error, set_up),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
