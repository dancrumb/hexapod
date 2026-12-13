#ifndef UART_STATE_MACHINE_H
#define UART_STATE_MACHINE_H

#include <stddef.h>
#include <stdint.h>
#include "utils/stack.h"

typedef struct State State;

typedef void (*transition_handler)(Stack *const stack, char signal, const State *const state);

typedef struct
{
    char symbol;
    const State *next_state;
    transition_handler on;
} Transition;

typedef struct State
{
    transition_handler on_enter;
    transition_handler on_exit;
    const Transition *transitions;
    size_t num_transitions;
} State;

typedef struct
{
    const State *current_state;
    Stack *stack;
} StateMachine;

StateMachine *createUartStateMachine();
void processSignal(StateMachine *const uart_state_machine_ptr, char signal);

#endif // STATE_MACHINE_H