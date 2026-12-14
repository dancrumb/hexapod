#include "uart_input.h"
#include <stdlib.h>
#include "hardware/uart.h"

#include "uart.h"
#include "fiber_queue.h"
#include "state_machine/uart_state_machine.h"

Fiber *createUartInputFiber(StateMachine *const sm)
{
    hard_assert(sm != NULL);

    UartInputState *fiberState = malloc(sizeof(UartInputState));
    hard_assert(fiberState != NULL);
    fiberState->sm = sm;

    return createFiber(uartInputFiberHandler, fiberState);
}

Fiber *uartInputFiberHandler(Fiber *const fiber)
{
    if (fiber == NULL)
    {
        return NULL;
    }

    UartInputState *state = fiber->state;
    if (state == NULL)
    {
        return NULL;
    }

    if (uart_is_readable(UART_ID))
    {
        char signal = uart_getc(UART_ID);
        processSignal(state->sm, signal);
    }

    return fiber;
}