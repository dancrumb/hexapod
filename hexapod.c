#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "hardware/clocks.h"
#include "fiber_queue.h"
#include "fibers/move_leg.h"
#include "fibers/console.h"

#define UART_ID uart0
#define BAUD_RATE 115200

int main()
{
    // stdio_init_all();

    set_sys_clock_khz(300000, true);

    // Move UART
    gpio_set_function(16, GPIO_FUNC_UART);
    gpio_set_function(17, GPIO_FUNC_UART);
    uart_init(UART_ID, BAUD_RATE);

    FiberQueue *fiberQueue = createFiberQueue();

    // Add the 6 fibers for moving the legs
    for (int i = 0; i < 6; i++)
    {
        addFiber(fiberQueue, getLegFiber(i));
    }

    MessageQueue messageQueue = createMessageQueue();
    addFiber(fiberQueue, createConsoleFiber(messageQueue));

    sendMessage(messageQueue, "Hexapod Initialization Complete");

    while (true)
    {
        Fiber *fiber = getFiber(fiberQueue);
        if (fiber != NULL)
        {
            fiber = fiber->handler(fiber);
            if (fiber != NULL)
            {
                addFiber(fiberQueue, fiber);
            }
        }
    }
}
