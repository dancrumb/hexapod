#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <cmocka.h>

#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "calibration.h"
#include "eeprom.h"
#include "errors.h"
#include "fiber_queue.h"
#include "servo_config.h"
#include "servo_pulses.h"
#include "fibers/console.h"
#include "fibers/move_leg.h"
#include "state_machine/uart_states.h"

#define BACK '\004'

/*
 * Calibration is driven through the UART state machine, as it is on the
 * robot. This file stands in for the console: it collects each message,
 * with a newline after it, in `output`.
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

static FiberQueue *fiberQueue;
static StateMachine *sm;

static int set_up(void **state)
{
    (void)state;
    output[0] = '\0';
    for (int leg = 0; leg < 6; leg++)
    {
        for (int joint = 0; joint < JOINT_COUNT; joint++)
        {
            legs[leg][joint] = (JointState){
                .pin = leg * JOINT_COUNT + joint,
                .current = CENTER_POINT_uS,
                .target = CENTER_POINT_uS,
                .calibration = {.minus90_uS = MINUS90_uS, .center_uS = CENTER_POINT_uS, .plus90_uS = PLUS90_uS},
                .speed = SPEED_NORMAL,
            };
        }
    }

    host_eeprom = (HostEeprom){.present = true, .address = 0x51, .writeCycleUs = 3000};
    memset(host_eeprom.memory, 0xFF, sizeof host_eeprom.memory);
    eepromInit();
    errorsInit();
    return 0;
}

/*
 * Each test makes its own state machine, and frees it at the end: cmocka
 * checks for leaks before a teardown would run.
 */
static void start(void)
{
    fiberQueue = createFiberQueue();
    sm = createUartStateMachine(&messages, fiberQueue);
}

/* Backs out to READY, which empties the stack, then frees the state machine. */
static void finish(void)
{
    while (sm->current_state != READY)
    {
        processSignal(sm, BACK);
    }
    assert_null(sm->stack->head);
    free(sm->stack);
    free(sm);
    destroyFiberQueue(fiberQueue);
}

static void send(const char *keys)
{
    for (; *keys != '\0'; keys++)
    {
        processSignal(sm, *keys);
    }
}

/* What servoConfigLoad() finds in the EEPROM at startup. */
static void load(ServoConfig config)
{
    assert_true(servoConfigLoad(config));
    assert_uint_equal(0, errorsGet());
}

/* Picking a position sends the joint to it. */
static void test_picking_a_position_moves_the_joint(void **state)
{
    (void)state;
    start();
    legs[3][KNEE].calibration = (ServoCalibration){.minus90_uS = 600, .center_uS = 1400, .plus90_uS = 2300};

    send("CK3+");
    assert_uint_equal(MODIFY_POSITION, sm->current_state);
    assert_uint_equal(2300, legs[3][KNEE].target);

    send("\004-");
    assert_uint_equal(600, legs[3][KNEE].target);

    send("\004C");
    assert_uint_equal(1400, legs[3][KNEE].target);

    finish();
}

/* w and s step by 1 µs, W and S by 10 µs, and the joint follows. */
static void test_w_and_s_adjust_the_picked_point(void **state)
{
    (void)state;
    start();
    send("CA5C");

    send("w");
    assert_uint_equal(1501, legs[5][ANKLE].calibration.center_uS);
    send("W");
    assert_uint_equal(1511, legs[5][ANKLE].calibration.center_uS);
    send("s");
    assert_uint_equal(1510, legs[5][ANKLE].calibration.center_uS);
    send("SS");
    assert_uint_equal(1490, legs[5][ANKLE].calibration.center_uS);
    assert_uint_equal(1490, legs[5][ANKLE].target);
    assert_non_null(strstr(output, "Width: 1490 us\n"));
    assert_uint_equal(MODIFY_POSITION, sm->current_state);

    // Only the picked point of the picked joint changes
    assert_uint_equal(MINUS90_uS, legs[5][ANKLE].calibration.minus90_uS);
    assert_uint_equal(PLUS90_uS, legs[5][ANKLE].calibration.plus90_uS);
    assert_uint_equal(CENTER_POINT_uS, legs[4][ANKLE].calibration.center_uS);
    assert_uint_equal(CENTER_POINT_uS, legs[5][KNEE].calibration.center_uS);

    finish();
}

/* The ends stay within the servo's range. */
static void test_ends_stay_within_the_servo_range(void **state)
{
    (void)state;
    start();
    legs[0][HIP].calibration = (ServoCalibration){.minus90_uS = 505, .center_uS = 1500, .plus90_uS = 2495};

    send("CH0-S");
    assert_uint_equal(SERVO_MIN_WIDTH_uS, legs[0][HIP].calibration.minus90_uS);
    send("\004+W");
    assert_uint_equal(SERVO_MAX_WIDTH_uS, legs[0][HIP].calibration.plus90_uS);

    finish();
}

/* An end can't reach the centre, and the centre can't reach either end. */
static void test_ends_stay_either_side_of_the_centre(void **state)
{
    (void)state;
    start();
    legs[1][KNEE].calibration = (ServoCalibration){.minus90_uS = 1490, .center_uS = 1500, .plus90_uS = 1515};

    send("CK1-W");
    assert_uint_equal(1499, legs[1][KNEE].calibration.minus90_uS);
    send("\004+SS");
    assert_uint_equal(1501, legs[1][KNEE].calibration.plus90_uS);

    legs[1][KNEE].calibration = (ServoCalibration){.minus90_uS = 1490, .center_uS = 1500, .plus90_uS = 1515};
    send("\004CWW");
    assert_uint_equal(1514, legs[1][KNEE].calibration.center_uS);
    send("SSSS");
    assert_uint_equal(1491, legs[1][KNEE].calibration.center_uS);

    finish();
}

/* A reversed servo, with -90° above its centre, is clamped the same way. */
static void test_reversed_servo_stays_either_side_of_the_centre(void **state)
{
    (void)state;
    start();
    legs[2][ANKLE].calibration = (ServoCalibration){.minus90_uS = 2400, .center_uS = 1500, .plus90_uS = 600};

    send("CA2-W");
    assert_uint_equal(2410, legs[2][ANKLE].calibration.minus90_uS);
    send("\004+W");
    assert_uint_equal(610, legs[2][ANKLE].calibration.plus90_uS);
    send("\004CS");
    assert_uint_equal(1490, legs[2][ANKLE].calibration.center_uS);

    finish();
}

/* P stores every calibration, and stays in the state it was pressed in. */
static void test_p_programs_the_eeprom_from_every_calibration_state(void **state)
{
    (void)state;
    start();
    static const struct
    {
        const char *keys;
        uint8_t state;
    } steps[] = {
        {"C", AWAITING_JOINT},
        {"K", AWAITING_LEG},
        {"4", AWAITING_POSITION},
        {"+", MODIFY_POSITION},
    };

    for (size_t i = 0; i < sizeof steps / sizeof steps[0]; i++)
    {
        send(steps[i].keys);
        legs[4][KNEE].calibration.plus90_uS = 2000 + i;
        memset(host_eeprom.memory, 0xFF, sizeof host_eeprom.memory);

        send("P");
        assert_uint_equal(steps[i].state, sm->current_state);
        ServoConfig config;
        load(config);
        assert_uint_equal(2000 + i, config[4][KNEE].plus90_uS);
    }

    // Every joint is saved where startup loads it from
    legs[0][HIP].calibration = (ServoCalibration){.minus90_uS = 610, .center_uS = 1520, .plus90_uS = 2430};
    legs[5][ANKLE].calibration = (ServoCalibration){.minus90_uS = 2390, .center_uS = 1480, .plus90_uS = 570};
    send("P");
    ServoConfig config;
    load(config);
    for (int leg = 0; leg < 6; leg++)
    {
        for (int joint = 0; joint < JOINT_COUNT; joint++)
        {
            const ServoCalibration *calibration = &legs[leg][joint].calibration;
            assert_uint_equal(calibration->minus90_uS, config[leg][joint].minus90_uS);
            assert_uint_equal(calibration->center_uS, config[leg][joint].center_uS);
            assert_uint_equal(calibration->plus90_uS, config[leg][joint].plus90_uS);
        }
    }
    for (size_t i = SERVO_CONFIG_BLOCK_SIZE; i < EEPROM_SIZE; i++)
    {
        assert_uint_equal(0xFF, host_eeprom.memory[i]);
    }
    assert_non_null(strstr(output, "Calibrations saved to EEPROM\n"));

    // The selection is still on the stack, so w still works after P
    send("w");
    assert_uint_equal(2004, legs[4][KNEE].calibration.plus90_uS);

    finish();
}

/* P says so when the EEPROM doesn't answer. */
static void test_p_reports_a_failed_write(void **state)
{
    (void)state;
    start();
    host_eeprom.present = false;

    send("CP");
    assert_uint_equal(AWAITING_JOINT, sm->current_state);
    assert_non_null(strstr(output, "Failed to save calibrations to EEPROM\n"));
    assert_uint_equal(ERROR_EEPROM, errorsGet());

    finish();
}

int main(void)
{
    const struct CMUnitTest tests[] = {
        cmocka_unit_test_setup(test_picking_a_position_moves_the_joint, set_up),
        cmocka_unit_test_setup(test_w_and_s_adjust_the_picked_point, set_up),
        cmocka_unit_test_setup(test_ends_stay_within_the_servo_range, set_up),
        cmocka_unit_test_setup(test_ends_stay_either_side_of_the_centre, set_up),
        cmocka_unit_test_setup(test_reversed_servo_stays_either_side_of_the_centre, set_up),
        cmocka_unit_test_setup(test_p_programs_the_eeprom_from_every_calibration_state, set_up),
        cmocka_unit_test_setup(test_p_reports_a_failed_write, set_up),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
