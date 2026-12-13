#ifndef UART_STATE_MACHINE_H
#define UART_STATE_MACHINE_H

#include <stddef.h>
#include "../fibers/console.h"
#include "utils/stack.h"

typedef struct State State;

typedef void (*transition_handler)(Stack *const stack, char signal, const State *const state);

typedef struct
{
    const char symbol;
    const uint8_t next_state;
    const transition_handler on;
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
    uint8_t current_state;
    Stack *stack;
    MessageQueue messages;
} StateMachine;

StateMachine *createUartStateMachine(MessageQueue const messages);
void processSignal(StateMachine *const uart_state_machine_ptr, char signal);

#endif // STATE_MACHINE_H