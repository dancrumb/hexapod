#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <cmocka.h>

#include "pico/stdlib.h"
#include "fiber_queue.h"
#include "fibers/console.h"
#include "fibers/dump.h"
#include "fibers/move_leg.h"
#include "state_machine/uart_states.h"

/*
 * Pressing D in the READY state queues a fiber that prints every servo's
 * state and calibration. This file stands in for the console: it collects
 * each message, with a newline after it, in `output`.
 */
static Queue messages;
static char output[8192];

void sendMessage(MessageQueue const messageQueue, const char *const message)
{
    assert_ptr_equal(&messages, messageQueue);
    assert_true(strlen(output) + strlen(message) + 2 <= sizeof output);
    strcat(output, message);
    strcat(output, "\n");
}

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

/* Every joint gets a line of its own in each table, under its headings. */
static void test_dump_lists_every_joint(void **state)
{
    (void)state;
    run_dump();

    static const char *const names[] = {"hip", "knee", "ankle"};
    const char *calibrations = strstr(output, "Servo calibrations");
    assert_non_null(calibrations);
    for (int leg = 0; leg < 6; leg++)
    {
        for (int joint = 0; joint < JOINT_COUNT; joint++)
        {
            char line[80];
            snprintf(line, sizeof line, "\n%3d  %-5s  Q%-5d  ", leg, names[joint], leg * JOINT_COUNT + joint);
            const char *found = strstr(output, line);
            assert_non_null(found);
            assert_true(found < calibrations);
            snprintf(line, sizeof line, "\n%3d  %-5s  ", leg, names[joint]);
            assert_non_null(strstr(calibrations, line));
        }
    }
    // Two tables of 18, each with a title, headings and a blank line above,
    // and a blank line at the end
    assert_uint_equal(2 * (18 + 3) + 1, count_lines(output));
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
        cmocka_unit_test_setup(test_d_queues_one_dump_fiber, set_up),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
