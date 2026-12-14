#include <stdlib.h>

#include "pico/stdlib.h"
#include "hardware/watchdog.h"
#include "utils/stack.h"
#include "uart_states.h"
#include "fibers/dump.h"

// Ctrl+D goes back one step
#define BACK '\004'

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

void increase_position(StateMachine *const sm, char signal, const State *const state)
{
    (void)signal;
    (void)state;

    /**
     * Pop the last three signals from the stack and store them in args.
     * The order is preserved as they are pushed back onto the stack in reverse order.
     */
    const char *args[3] = {(char *)pop(sm->stack)->data, (char *)pop(sm->stack)->data, (char *)pop(sm->stack)->data};

    hard_assert(args[0] != NULL);
    hard_assert(args[1] != NULL);
    hard_assert(args[2] != NULL);

    /**
     * Push the signals back onto the stack in reverse order to maintain the original order.
     */
    for (size_t i = 0; i < 3; i++)
    {
        StackNode *node = malloc(sizeof(StackNode));
        hard_assert(node != NULL);
        node->data = (void *)args[i];
        node->next = NULL;
        push(sm->stack, node);
    }
}

void reset(StateMachine *const sm, char signal, const State *const state)
{
    (void)signal;
    (void)state;
    (void)sm;
    watchdog_reboot(0, 0, 0);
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
            {.symbol = BACK, .next_state = AWAITING_JOINT, .on = pop_signal}, ),
    },
    [AWAITING_POSITION] = {
        .on_enter = NULL,
        .on_exit = NULL,
        TRANSITIONS(
            {.symbol = 'P', .next_state = MODIFY_POSITION, .on = push_signal},
            {.symbol = 'M', .next_state = MODIFY_POSITION, .on = push_signal},
            {.symbol = 'C', .next_state = MODIFY_POSITION, .on = push_signal},
            {.symbol = BACK, .next_state = AWAITING_LEG, .on = pop_signal}, ),
    },
    [MODIFY_POSITION] = {
        .on_enter = NULL,
        .on_exit = NULL,
        TRANSITIONS(
            {.symbol = 's', .next_state = MODIFY_POSITION, .on = push_signal},
            {.symbol = 'w', .next_state = MODIFY_POSITION, .on = push_signal},
            {.symbol = 'C', .next_state = MODIFY_POSITION, .on = push_signal},
            {.symbol = BACK, .next_state = AWAITING_POSITION, .on = pop_signal}, ),
    },
};
// clang-format on
