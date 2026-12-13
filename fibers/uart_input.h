#ifndef UART_INPUT_H
#define UART_INPUT_H

#include "state_machine/uart_state_machine.h"
#include "../fiber_queue.h"

typedef struct
{
    StateMachine *sm;
} UartInputState;

Fiber *createUartInputFiber(StateMachine *const sm);
Fiber *uartInputFiberHandler(Fiber *const fiber);

#endif