#include <stdio.h>
#include "pico/stdlib.h"
#include "fiber_queue.h"
#include "fibers/move_leg.h"
#include "fibers/console.h"

int main()
{
    stdio_init_all();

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
        sleep_ms(1000);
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
