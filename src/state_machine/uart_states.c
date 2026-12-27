#include <stdio.h>
#include <stdlib.h>
#include "utils/reset_chip.h"
#include "pico/stdlib.h"
#include "hardware/watchdog.h"
#include "utils/stack.h"
#include "uart_states.h"
#include "fibers/dump.h"
#include "fibers/move_leg.h"
#include "calibration.h"

// Ctrl+D goes back one step
#define BACK '\004'

/**
 * Pushes a signal to the SM stack
 *
 * This gives us a way to record the history of signals that got us to our current state. This
 * information can be used to control any transition, entry, or exit functions
 */
void push_signal(StateMachine *const sm, char signal, const State *const state)
{
    (void)state; // unused, but required by the transition_handler signature
    hard_assert(sm->stack != NULL);

    StackNode *node = malloc(sizeof(StackNode));
    char *data = malloc(sizeof(char));
    hard_assert(data != NULL);
    *data = signal;

    hard_assert(node != NULL);
    node->data = data;
    node->next = NULL;

    push(sm->stack, node);
}

void pop_signal(StateMachine *const sm, char signal, const State *const state)
{
    (void)state;  // unused, but required by the transition_handler signature
    (void)signal; // unused, but required by the transition_handler signature
    hard_assert(sm->stack != NULL);

    StackNode *node = pop(sm->stack);
    if (node)
    {
        free(node->data);
        free(node);
    }
}

/**
 * The joint and calibration point picked in calibration mode. The stack
 * holds the keys pressed to pick them: joint, then leg, then position on top.
 */
typedef struct Selection
{
    JointState *joint;
    CalibrationPoint point;
} Selection;

static Selection selection(const StateMachine *const sm)
{
    const StackNode *position = sm->stack->head;
    hard_assert(position != NULL && position->next != NULL && position->next->next != NULL);
    const char positionKey = *(const char *)position->data;
    const char legKey = *(const char *)position->next->data;
    const char jointKey = *(const char *)position->next->next->data;

    hard_assert(legKey >= '0' && legKey <= '5');
    JointId joint = HIP;
    switch (jointKey)
    {
    case 'H':
        joint = HIP;
        break;
    case 'K':
        joint = KNEE;
        break;
    case 'A':
        joint = ANKLE;
        break;
    default:
        hard_assert(false);
    }

    CalibrationPoint point = CALIBRATION_CENTER;
    switch (positionKey)
    {
    case '-':
        point = CALIBRATION_MINUS90;
        break;
    case 'C':
        point = CALIBRATION_CENTER;
        break;
    case '+':
        point = CALIBRATION_PLUS90;
        break;
    default:
        hard_assert(false);
    }

    return (Selection){.joint = &legs[legKey - '0'][joint], .point = point};
}

/** Picks a calibration point, and sends the joint to it. */
void select_position(StateMachine *const sm, char signal, const State *const state)
{
    push_signal(sm, signal, state);
    const Selection picked = selection(sm);
    calibrationMoveTo(picked.joint, picked.point);
}

/** w and s change the picked calibration point by 1 µs; W and S by 10 µs. */
void adjust_position(StateMachine *const sm, char signal, const State *const state)
{
    (void)state;
    int delta = 0;
    switch (signal)
    {
    case 'w':
        delta = 1;
        break;
    case 's':
        delta = -1;
        break;
    case 'W':
        delta = 10;
        break;
    case 'S':
        delta = -10;
        break;
    default:
        hard_assert(false);
    }

    const Selection picked = selection(sm);
    calibrationAdjust(picked.joint, picked.point, delta);

    char msg[32];
    snprintf(msg, sizeof msg, "Width: %u us", calibrationWidth(picked.joint, picked.point));
    sendMessage(sm->messages, msg);
}

/** Writes every joint's calibration to the EEPROM. */
void program_eeprom(StateMachine *const sm, char signal, const State *const state)
{
    (void)signal;
    (void)state;
    sendMessage(sm->messages, calibrationSave() ? "Calibrations saved to EEPROM" : "Failed to save calibrations to EEPROM");
}

void reset(StateMachine *const sm, char signal, const State *const state)
{
    (void)signal;
    (void)state;
    (void)sm;
    reset_chip();
}

void dump(StateMachine *const sm, char signal, const State *const state)
{
    (void)signal;
    (void)state;
    addFiber(sm->fiberQueue, createDumpFiber(sm->messages));
}

/** Sets a state's transitions, and counts them so the two can't disagree. */
#define TRANSITIONS(...)                              \
    .transitions = (const Transition[]){__VA_ARGS__}, \
    .num_transitions = sizeof((const Transition[]){__VA_ARGS__}) / sizeof(Transition)

// clang-format off: it joins each TRANSITIONS() list onto one line
const State states[NUM_STATES] = {
    [ENTRY] = {
        .on_enter = NULL,
        .on_exit = NULL,
        TRANSITIONS(
            {
                .symbol = '\0',
                .next_state = READY,
            }, ),
    },
    [READY] = {
        .on_enter = NULL,
        .on_exit = NULL,
        TRANSITIONS(
            {.symbol = 'D', .next_state = READY, .on = dump},
            {.symbol = 'R', .next_state = READY, .on = reset},
            {.symbol = 'C', .next_state = AWAITING_JOINT}, ),
    },
    [AWAITING_JOINT] = {
        .on_enter = NULL,
        .on_exit = NULL,
        TRANSITIONS(
            {
                .symbol = 'A',
                .next_state = AWAITING_LEG,
                .on = push_signal,
            },
            {.symbol = 'H', .next_state = AWAITING_LEG, .on = push_signal},
            {.symbol = 'K', .next_state = AWAITING_LEG, .on = push_signal},
            {.symbol = 'P', .next_state = AWAITING_JOINT, .on = program_eeprom},
            {.symbol = BACK, .next_state = READY, .on = pop_signal}, ),
    },
    [AWAITING_LEG] = {
        .on_enter = NULL,
        .on_exit = NULL,
        TRANSITIONS(
            {.symbol = '0', .next_state = AWAITING_POSITION, .on = push_signal},
            {.symbol = '1', .next_state = AWAITING_POSITION, .on = push_signal},
            {.symbol = '2', .next_state = AWAITING_POSITION, .on = push_signal},
            {.symbol = '3', .next_state = AWAITING_POSITION, .on = push_signal},
            {.symbol = '4', .next_state = AWAITING_POSITION, .on = push_signal},
            {.symbol = '5', .next_state = AWAITING_POSITION, .on = push_signal},
            {.symbol = 'P', .next_state = AWAITING_LEG, .on = program_eeprom},
            {.symbol = BACK, .next_state = AWAITING_JOINT, .on = pop_signal}, ),
    },
    [AWAITING_POSITION] = {
        .on_enter = NULL,
        .on_exit = NULL,
        TRANSITIONS(
            {.symbol = '+', .next_state = MODIFY_POSITION, .on = select_position},
            {.symbol = '-', .next_state = MODIFY_POSITION, .on = select_position},
            {.symbol = 'C', .next_state = MODIFY_POSITION, .on = select_position},
            {.symbol = 'P', .next_state = AWAITING_POSITION, .on = program_eeprom},
            {.symbol = BACK, .next_state = AWAITING_LEG, .on = pop_signal}, ),
    },
    [MODIFY_POSITION] = {
        .on_enter = NULL,
        .on_exit = NULL,
        TRANSITIONS(
            {.symbol = 'w', .next_state = MODIFY_POSITION, .on = adjust_position},
            {.symbol = 's', .next_state = MODIFY_POSITION, .on = adjust_position},
            {.symbol = 'W', .next_state = MODIFY_POSITION, .on = adjust_position},
            {.symbol = 'S', .next_state = MODIFY_POSITION, .on = adjust_position},
            {.symbol = 'P', .next_state = MODIFY_POSITION, .on = program_eeprom},
            {.symbol = BACK, .next_state = AWAITING_POSITION, .on = pop_signal}, ),
    },
};
// clang-format on
