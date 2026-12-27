#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"
#include "utils/stack.h"
#include "uart_state_machine.h"
#include "uart_states.h"
#include "../fibers/console.h"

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
            current_state.on_exit(uart_state_machine_ptr, signal, &current_state);
        }

        next_state_id = transition->next_state;

        const State *nextState = &states[next_state_id];
        uart_state_machine_ptr->current_state = next_state_id;
        if (transition->on)
        {
            transition->on(uart_state_machine_ptr, signal, nextState);
        }
        if (nextState->on_enter)
        {
            nextState->on_enter(uart_state_machine_ptr, signal, nextState);
        }
    }
    snprintf(msg, 64, "Next State: 0x%02x\0", next_state_id);
    sendMessage(uart_state_machine_ptr->messages, msg);
}

StateMachine *createUartStateMachine(MessageQueue *const messages, FiberQueue *const fiberQueue)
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
        .fiberQueue = fiberQueue,
    };

    processSignal(uart_state_machine_ptr, '\0');

    return uart_state_machine_ptr;
}
