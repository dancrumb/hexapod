#ifndef UART_STATES_H
#define UART_STATES_H

#include "uart_state_machine.h"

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

/** Every state of the UART state machine, indexed by StateName. */
extern const State states[NUM_STATES];

#endif // UART_STATES_H
