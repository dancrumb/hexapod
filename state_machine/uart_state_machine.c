#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"
#include "hardware/watchdog.h"
#include "utils/stack.h"
#include "uart_state_machine.h"
#include "../fibers/console.h"

#define ESC '\033'

enum StateName
{
    ENTRY,
    READY,
    AWAITING_JOINT,
    AWAITING_LEG,
    AWAITING_POSITION,
    MODIFY_POSITION,
    NUM_STATES,
};

void push_signal(Stack *const stack, char signal, const State *const state)
{
    (void)state; // unused, but required by the transition_handler signature
    hard_assert(stack != NULL);

    StackNode *node = malloc(sizeof(StackNode));
    char *data = malloc(sizeof(char));
    hard_assert(data != NULL);
    *data = signal;

    hard_assert(node != NULL);
    node->data = data;
    node->next = NULL;

    push(stack, node);
}

void pop_signal(Stack *const stack, char signal, const State *const state)
{
    (void)state;  // unused, but required by the transition_handler signature
    (void)signal; // unused, but required by the transition_handler signature
    hard_assert(stack != NULL);

    StackNode *node = pop(stack);
    if (node)
    {
        free(node->data);
        free(node);
    }
}

void increase_position(Stack *const stack, char signal, const State *const state)
{
    (void)signal;
    (void)state;

    /**
     * Pop the last three signals from the stack and store them in args.
     * The order is preserved as they are pushed back onto the stack in reverse order.
     */
    const char *args[3] = {(char *)pop(stack)->data, (char *)pop(stack)->data, (char *)pop(stack)->data};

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
        push(stack, node);
    }
}

void reset(Stack *const stack, char signal, const State *const state)
{
    (void)signal;
    (void)state;
    (void)stack;
    watchdog_reboot(0, 0, 0);
}

static const State states[NUM_STATES] = {
    [ENTRY] = {
        .on_enter = NULL,
        .on_exit = NULL,
        .transitions = (const Transition[]){
            {
                .symbol = '\0',
                .next_state = READY,
            },
        },
        .num_transitions = 1,
    },
    [READY] = {
        .on_enter = NULL,
        .on_exit = NULL,
        .transitions = (const Transition[]){
            {.symbol = 'D', .next_state = READY},
            {.symbol = 'R', .next_state = READY, .on = reset},
            {.symbol = 'C', .next_state = AWAITING_JOINT},
        },
        .num_transitions = 3,
    },
    [AWAITING_JOINT] = {
        .on_enter = NULL,
        .on_exit = NULL,
        .transitions = (const Transition[]){
            {
                .symbol = 'A',
                .next_state = AWAITING_LEG,
                .on = push_signal,
            },
            {.symbol = 'H', .next_state = AWAITING_LEG, .on = push_signal},
            {.symbol = 'K', .next_state = AWAITING_LEG, .on = push_signal},
            {.symbol = ESC, .next_state = READY, .on = pop_signal},
        },
        .num_transitions = 4,
    },
    [AWAITING_LEG] = {
        .on_enter = NULL,
        .on_exit = NULL,
        .transitions = (const Transition[]){
            {.symbol = '0', .next_state = AWAITING_POSITION, .on = push_signal},
            {.symbol = '1', .next_state = AWAITING_POSITION, .on = push_signal},
            {.symbol = '2', .next_state = AWAITING_POSITION, .on = push_signal},
            {.symbol = '3', .next_state = AWAITING_POSITION, .on = push_signal},
            {.symbol = '4', .next_state = AWAITING_POSITION, .on = push_signal},
            {.symbol = '5', .next_state = AWAITING_POSITION, .on = push_signal},
            {.symbol = ESC, .next_state = READY, .on = pop_signal},
        },
        .num_transitions = 7,
    },
    [AWAITING_POSITION] = {
        .on_enter = NULL,
        .on_exit = NULL,
        .transitions = (const Transition[]){
            {.symbol = 'P', .next_state = MODIFY_POSITION, .on = push_signal},
            {.symbol = 'M', .next_state = MODIFY_POSITION, .on = push_signal},
            {.symbol = 'C', .next_state = MODIFY_POSITION, .on = push_signal},
            {.symbol = ESC, .next_state = READY, .on = pop_signal},
        },
        .num_transitions = 4,
    },
    [MODIFY_POSITION] = {
        .on_enter = NULL,
        .on_exit = NULL,
        .transitions = (const Transition[]){
            {.symbol = 's', .next_state = MODIFY_POSITION, .on = push_signal},
            {.symbol = 'w', .next_state = MODIFY_POSITION, .on = push_signal},
            {.symbol = 'C', .next_state = MODIFY_POSITION, .on = push_signal},
            {.symbol = ESC, .next_state = READY, .on = pop_signal},
        },
        .num_transitions = 4,
    },
};

int findTransition(const State *const state, char symbol)
{
    for (size_t i = 0; i < state->num_transitions; i++)
    {
        if (state->transitions[i].symbol == symbol)
        {
            return i;
        }
    }
    return -1;
}

void processSignal(StateMachine *const uart_state_machine_ptr, char signal)
{
    hard_assert(uart_state_machine_ptr != NULL);
    char msg[64];

    snprintf(msg, 64, "Signal 0x%02x\0", signal);
    sendMessage(uart_state_machine_ptr->messages, msg);

    const uint8_t current_state_id = uart_state_machine_ptr->current_state;
    snprintf(msg, 64, "Current State: 0x%02x\0", current_state_id);
    sendMessage(uart_state_machine_ptr->messages, msg);

    const State current_state = states[current_state_id];

    const int transitionId = findTransition(&current_state, signal);

    snprintf(msg, 64, "Transtion found 0x%02x\0", transitionId);
    sendMessage(uart_state_machine_ptr->messages, msg);

    uint8_t next_state_id = current_state_id;
    if (transitionId >= 0)
    {
        hard_assert(transitionId < current_state.num_transitions);

        const Transition *transition = &(current_state.transitions[transitionId]);
        hard_assert(transition != NULL);

        if (current_state.on_exit != NULL)
        {
            current_state.on_exit(uart_state_machine_ptr->stack, signal, &current_state);
        }

        next_state_id = transition->next_state;

        const State *nextState = &states[next_state_id];
        uart_state_machine_ptr->current_state = next_state_id;
        if (transition->on)
        {
            transition->on(uart_state_machine_ptr->stack, signal, nextState);
        }
        if (nextState->on_enter)
        {
            nextState->on_enter(uart_state_machine_ptr->stack, signal, nextState);
        }
    }
    snprintf(msg, 64, "Next State: %i\0", next_state_id);
    sendMessage(uart_state_machine_ptr->messages, msg);
}

StateMachine *createUartStateMachine(MessageQueue const messages)
{
    StateMachine *uart_state_machine_ptr = malloc(sizeof(StateMachine));
    if (!uart_state_machine_ptr)
    {
        return NULL;
    }

    *uart_state_machine_ptr = (StateMachine){
        .current_state = ENTRY,
        .stack = createStack(),
        .messages = messages,
    };

    processSignal(uart_state_machine_ptr, '\0');

    return uart_state_machine_ptr;
}
