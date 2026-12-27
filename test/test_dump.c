#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <cmocka.h>

#include "pico/stdlib.h"
#include "hardware/adc.h"
#include "hardware/i2c.h"
#include "eeprom.h"
#include "errors.h"
#include "servo_config.h"
#include "fiber_queue.h"
#include "fibers/battery.h"
#include "fibers/console.h"
#include "fibers/dump.h"
#include "fibers/move_leg.h"
#include "state_machine/uart_states.h"

/*
 * Pressing D in the READY state queues a fiber that prints the battery's
 * voltages, every servo's state and calibration, and the calibrations saved
 * in the EEPROM. This
 * file stands in for the console: it collects each message, with a newline
 * after it, in `output`. The EEPROM is the fake one in stubs/i2c_host.c.
 * Each test starts with the default calibrations saved in it.
 */
static Queue messages;
static char output[8192];

void sendMessage(MessageQueue *const messageQueue, const char *const message)
{
    assert_ptr_equal(&messages, messageQueue);
    assert_true(strlen(output) + strlen(message) + 2 <= sizeof output);
    strcat(output, message);
    strcat(output, "\n");
}

/* Puts block in the EEPROM where servo_config.h saves it, with the right checksum. */
static void put_block(ServoConfigBlock *block)
{
    block->checksum = servoConfigChecksum(block->servos);
    memcpy(host_eeprom.memory, block, sizeof *block);
}

static ServoConfigBlock get_block(void)
{
    ServoConfigBlock block;
    memcpy(&block, host_eeprom.memory, sizeof block);
    return block;
}

static void save_defaults(void)
{
    ServoConfigBlock block = {.header = SERVO_CONFIG_HEADER};
    for (int leg = 0; leg < 6; leg++)
    {
        for (int joint = 0; joint < JOINT_COUNT; joint++)
        {
            block.servos[leg][joint] =
                (ServoCalibration){.minus90_uS = MINUS90_uS, .center_uS = CENTER_POINT_uS, .plus90_uS = PLUS90_uS};
        }
    }
    put_block(&block);
}

static int set_up(void **state)
{
    (void)state;
    output[0] = '\0';
    host_time_us = 0;
    host_eeprom = (HostEeprom){.present = true, .address = 0x51, .writeCycleUs = 5000};
    memset(host_eeprom.memory, 0xFF, sizeof host_eeprom.memory);
    eepromInit();
    save_defaults();
    for (int leg = 0; leg < 6; leg++)
    {
        for (int joint = 0; joint < JOINT_COUNT; joint++)
        {
            legs[leg][joint] = (JointState){
                .pin = leg * JOINT_COUNT + joint,
                .current = CENTER_POINT_uS,
                .target = PLUS90_uS,
                .calibration = {.minus90_uS = MINUS90_uS, .center_uS = CENTER_POINT_uS, .plus90_uS = PLUS90_uS},
                .speed = SPEED_NORMAL,
            };
        }
    }
    return 0;
}

static size_t count_lines(const char *text)
{
    size_t lines = 0;
    for (; *text != '\0'; text++)
    {
        lines += *text == '\n';
    }
    return lines;
}

/* Runs a dump fiber once. cmocka fails the test if the fiber isn't freed. */
static void run_dump(void)
{
    Fiber *fiber = createDumpFiber(&messages);
    assert_non_null(fiber);
    assert_null(fiber->handler(fiber));
}

/* Asserts that line is in output somewhere from from up to, but not at, to. */
static void assert_line_between(const char *line, const char *from, const char *to)
{
    const char *found = strstr(from, line);
    assert_non_null(found);
    assert_true(found < to);
}

/* Every joint gets a line of its own in each table, under its headings. */
static void test_dump_lists_every_joint(void **state)
{
    (void)state;
    run_dump();

    static const char *const names[] = {"hip", "knee", "ankle"};
    const char *calibrations = strstr(output, "Servo calibrations");
    assert_non_null(calibrations);
    const char *stored = strstr(output, "Calibrations saved in EEPROM");
    assert_non_null(stored);
    assert_true(calibrations < stored);
    const char *end = output + strlen(output);
    for (int leg = 0; leg < 6; leg++)
    {
        for (int joint = 0; joint < JOINT_COUNT; joint++)
        {
            char line[80];
            snprintf(line, sizeof line, "\n%3d  %-5s  Q%-5d  ", leg, names[joint], leg * JOINT_COUNT + joint);
            assert_line_between(line, output, calibrations);
            snprintf(line, sizeof line, "\n%3d  %-5s  ", leg, names[joint]);
            assert_line_between(line, calibrations, stored);
            assert_line_between(line, stored, end);
        }
    }
    // The battery's title and message with a blank line above, then three
    // tables of 18, each with a title, headings and a blank line above, and a
    // blank line at the end
    assert_uint_equal(3 + 3 * (18 + 3) + 1, count_lines(output));
}

/* Each cell's own voltage is shown next to its balance tap's voltage from ground. */
static void test_dump_shows_the_battery_voltages(void **state)
{
    (void)state;
    errorsInit();
    host_adc = (HostAdc){0};
    Fiber *battery = createBatteryFiber();

    run_dump();
    assert_non_null(strstr(output, "\nBattery (mV)\nNot measured yet\n"));

    // Raw readings for S0, S1 and S2, near 11.7 V, 7.9 V and 4.0 V
    host_adc.readings[0] = 3377;
    host_adc.readings[1] = 3461;
    host_adc.readings[2] = 3505;
    for (int i = 0; i < BATTERY_SAMPLE_COUNT; i++)
    {
        host_time_us += BATTERY_SAMPLE_INTERVAL_uS;
        battery->handler(battery);
    }
    output[0] = '\0';
    run_dump();
    assert_non_null(strstr(output, "\nBattery (mV)\n"
                                   "Cell  Voltage  From ground\n"
                                   "   1     4000         4000\n"
                                   "   2     3900         7900\n"
                                   "   3     3799        11699\n"));

    free(battery->state);
    free(battery);
}

/* Each value comes from the joint it's printed next to, in the right column. */
static void test_dump_shows_the_joints_values(void **state)
{
    (void)state;
    JointState *joint = &legs[4][KNEE];
    joint->current = 987;
    joint->target = 2345;
    joint->speed = SPEED_FAST;
    joint->calibration = (ServoCalibration){.minus90_uS = 600, .center_uS = 1401, .plus90_uS = 2302};
    run_dump();

    assert_non_null(strstr(output, "\nLeg  Joint  Output  Current  Target  Speed\n"));
    assert_non_null(strstr(output, "\n  4  knee   Q13         987    2345  fast\n"));
    assert_non_null(strstr(output, "\nLeg  Joint  -90 deg  Centre  +90 deg\n"));
    assert_non_null(strstr(output, "\n  4  knee       600    1401     2302\n"));
}

/* The saved table shows what's in the EEPROM, not the calibration in use. */
static void test_dump_shows_the_stored_calibrations(void **state)
{
    (void)state;
    ServoConfigBlock block = get_block();
    block.servos[0][HIP] = (ServoCalibration){.minus90_uS = 510, .center_uS = 1490, .plus90_uS = 2470};
    block.servos[5][ANKLE] = (ServoCalibration){.minus90_uS = 620, .center_uS = 1550, .plus90_uS = 2380};
    put_block(&block);
    run_dump();

    const char *stored = strstr(output, "Calibrations saved in EEPROM");
    assert_non_null(stored);
    assert_non_null(strstr(stored, "\n  0  hip        510    1490     2470\n"));
    assert_non_null(strstr(stored, "\n  5  ankle      620    1550     2380\n"));
    assert_null(strstr(stored, "Damaged"));
}

/* Damaged calibrations are still shown, with a warning. */
static void test_dump_reports_damaged_calibrations(void **state)
{
    (void)state;
    ServoConfigBlock block = get_block();
    block.servos[0][HIP].center_uS = 1234;
    memcpy(host_eeprom.memory, &block, sizeof block); // keeps the old checksum
    run_dump();

    const char *stored = strstr(output, "Calibrations saved in EEPROM");
    assert_non_null(stored);
    assert_non_null(strstr(stored, "\nDamaged, so not in use\nLeg  Joint"));
    assert_non_null(strstr(stored, "    1234  "));
}

/* Without the header, nothing has been saved, so there's no table. */
static void test_dump_reports_no_saved_calibrations(void **state)
{
    (void)state;
    memset(host_eeprom.memory, 0xFF, sizeof host_eeprom.memory);
    run_dump();

    const char *stored = strstr(output, "Calibrations saved in EEPROM");
    assert_non_null(stored);
    assert_string_equal(strchr(stored, '\n'), "\nNone saved (header is 0xFFFF, not 0x5A5A)\n\n");
}

/* If the EEPROM doesn't answer, the dump says so instead of a table. */
static void test_dump_reports_a_missing_eeprom(void **state)
{
    (void)state;
    host_eeprom.present = false;
    run_dump();

    const char *stored = strstr(output, "Calibrations saved in EEPROM");
    assert_non_null(stored);
    assert_string_equal(strchr(stored, '\n'), "\nEEPROM not responding\n\n");
}

/* D adds the fiber to the queue, for the main loop to run, and stays in READY. */
static void test_d_queues_one_dump_fiber(void **state)
{
    (void)state;
    FiberQueue *fiberQueue = createFiberQueue();
    StateMachine *sm = createUartStateMachine(&messages, fiberQueue);
    assert_uint_equal(READY, sm->current_state);

    processSignal(sm, 'D');
    assert_uint_equal(READY, sm->current_state);
    assert_null(strstr(output, "Servo states"));

    Fiber *fiber = getFiber(fiberQueue);
    assert_non_null(fiber);
    assert_null(getFiber(fiberQueue));
    assert_null(fiber->handler(fiber));
    assert_non_null(strstr(output, "Servo states"));

    free(sm->stack);
    free(sm);
    destroyFiberQueue(fiberQueue);
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test_setup(test_dump_lists_every_joint, set_up),
        cmocka_unit_test_setup(test_dump_shows_the_joints_values, set_up),
        cmocka_unit_test_setup(test_dump_shows_the_battery_voltages, set_up),
        cmocka_unit_test_setup(test_dump_shows_the_stored_calibrations, set_up),
        cmocka_unit_test_setup(test_dump_reports_damaged_calibrations, set_up),
        cmocka_unit_test_setup(test_dump_reports_no_saved_calibrations, set_up),
        cmocka_unit_test_setup(test_dump_reports_a_missing_eeprom, set_up),
        cmocka_unit_test_setup(test_d_queues_one_dump_fiber, set_up),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
