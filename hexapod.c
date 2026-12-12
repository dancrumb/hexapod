#include <stdio.h>
#include <stdlib.h>

#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "fiber_queue.h"
#include "fibers/move_leg.h"
#include "fibers/console.h"
#include "servo_pulses.h"
#include "shift_register/shift_register.h"
#include <math.h>

#define BAUD_RATE 115200

int main()
{
    // stdio_init_all();

    // Move UART
    gpio_set_function(16, GPIO_FUNC_UART);
    gpio_set_function(17, GPIO_FUNC_UART);
    uart_init(UART_ID, BAUD_RATE);

    // The servo signals come from the shift registers. They start cleared,
    // so turning their outputs on here holds every servo line low until the
    // pulses start.
    shiftRegisterInit();
    shiftRegisterOutputEnable(true);

    FiberQueue *fiberQueue = createFiberQueue();

    // Add the 6 fibers for moving the legs
    for (int i = 0; i < 6; i++)
    {
        addFiber(fiberQueue, getLegFiber(i));
    }
    servoPulsesStart();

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
            for (size_t i = 0; i < 6; i++)
            {
                LegState *leg = &legs[i];
                for (int joint = 0; joint < JOINT_COUNT; joint++)
                {
                    if (leg->joints[joint].current == MINUS90_uS)
                    {
                        leg->joints[joint].target = PLUS90_uS;
                    }
                    else if (leg->joints[joint].current == PLUS90_uS)
                    {
                        leg->joints[joint].target = MINUS90_uS;
                    }
                }
            }
        }
    }
}
