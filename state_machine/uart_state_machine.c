#include <stdlib.h>
#include "pico/stdlib.h"
#include "utils/stack.h"
#include "uart_state_machine.h"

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

static const State states[NUM_STATES] = {
    [ENTRY] = {
        .on_enter = NULL,
        .on_exit = NULL,
        .transitions = NULL,
        .num_transitions = 0,
    },
    [READY] = {
        .on_enter = NULL,
        .on_exit = NULL,
        .transitions = (const Transition[]){
            {.symbol = 'D', .next_state = &states[READY]},
            {.symbol = 'C', .next_state = &states[AWAITING_JOINT]},
        },
        .num_transitions = 2,
    },
    [AWAITING_JOINT] = {
        .on_enter = NULL,
        .on_exit = NULL,
        .transitions = (const Transition[]){
            {
                .symbol = 'A',
                .next_state = &states[AWAITING_LEG],
                .on = push_signal,
            },
            {.symbol = 'H', .next_state = &states[AWAITING_LEG], .on = push_signal},
            {.symbol = 'K', .next_state = &states[AWAITING_LEG], .on = push_signal},
            {.symbol = ESC, .next_state = &states[READY], .on = pop_signal},
        },
        .num_transitions = 4,
    },
    [AWAITING_LEG] = {
        .on_enter = NULL,
        .on_exit = NULL,
        .transitions = (const Transition[]){
            {.symbol = '0', .next_state = &states[AWAITING_POSITION], .on = push_signal},
            {.symbol = '1', .next_state = &states[AWAITING_POSITION], .on = push_signal},
            {.symbol = '2', .next_state = &states[AWAITING_POSITION], .on = push_signal},
            {.symbol = '3', .next_state = &states[AWAITING_POSITION], .on = push_signal},
            {.symbol = '4', .next_state = &states[AWAITING_POSITION], .on = push_signal},
            {.symbol = '5', .next_state = &states[AWAITING_POSITION], .on = push_signal},
            {.symbol = ESC, .next_state = &states[READY], .on = pop_signal},
        },
        .num_transitions = 7,
    },
    [AWAITING_POSITION] = {
        .on_enter = NULL,
        .on_exit = NULL,
        .transitions = (const Transition[]){
            {.symbol = 'P', .next_state = &states[MODIFY_POSITION], .on = push_signal},
            {.symbol = 'M', .next_state = &states[MODIFY_POSITION], .on = push_signal},
            {.symbol = 'C', .next_state = &states[MODIFY_POSITION], .on = push_signal},
            {.symbol = ESC, .next_state = &states[READY], .on = pop_signal},
        },
        .num_transitions = 4,
    },
    [MODIFY_POSITION] = {
        .on_enter = NULL,
        .on_exit = NULL,
        .transitions = (const Transition[]){
            {.symbol = 's', .next_state = &states[MODIFY_POSITION], .on = push_signal},
            {.symbol = 'w', .next_state = &states[MODIFY_POSITION], .on = push_signal},
            {.symbol = 'C', .next_state = &states[MODIFY_POSITION], .on = push_signal},
            {.symbol = ESC, .next_state = &states[READY], .on = pop_signal},
        },
        .num_transitions = 4,
    },
};

const Transition *findTransition(const State *const state, char symbol)
{
    for (size_t i = 0; i < state->num_transitions; i++)
    {
        if (state->transitions[i].symbol == symbol || state->transitions[i].symbol == '\0')
        {
            return &state->transitions[i];
        }
    }
    return NULL;
}

void processSignal(StateMachine *const uart_state_machine_ptr, char signal)
{
    hard_assert(uart_state_machine_ptr != NULL);
    const State *current_state = uart_state_machine_ptr->current_state;
    hard_assert(current_state != NULL);
    const Transition *transition = findTransition(current_state, signal);
    if (transition)
    {
        if (current_state->on_exit)
        {
            current_state->on_exit(uart_state_machine_ptr->stack, signal, current_state);
        }
        uart_state_machine_ptr->current_state = transition->next_state;
        if (transition->on)
        {
            transition->on(uart_state_machine_ptr->stack, signal, transition->next_state);
        }
        if (transition->next_state->on_enter)
        {
            transition->next_state->on_enter(uart_state_machine_ptr->stack, signal, transition->next_state);
        }
    }
}

StateMachine *createUartStateMachine()
{
    StateMachine *uart_state_machine_ptr = malloc(sizeof(StateMachine));
    if (!uart_state_machine_ptr)
    {
        return NULL;
    }

    *uart_state_machine_ptr = (StateMachine){
        .current_state = &states[ENTRY],
        .stack = createStack(),
    };

    processSignal(uart_state_machine_ptr, '\0');

    return uart_state_machine_ptr;
}
