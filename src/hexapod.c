#include <stdio.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "hardware/watchdog.h"
#include "fibers/uart.h"
#include "fiber_queue.h"
#include "fibers/move_leg.h"
#include "fibers/console.h"
#include "fibers/uart_input.h"
#include "fibers/battery.h"
#include "servo_pulses.h"
#include "servo_config.h"
#include "eeprom.h"
#include "errors.h"
#include "events/events.h"
#include "state_machine/uart_state_machine.h"
#include "shift_register/shift_register.h"
#include "utils/reset_chip.h"
#include <math.h>

#define BAUD_RATE 115200

int main()
{
    // stdio_init_all();

    // Move UART
    gpio_set_function(16, GPIO_FUNC_UART);
    gpio_set_function(17, GPIO_FUNC_UART);
    // Hold RX at its idle level when nothing is plugged into the UART header,
    // so that noise isn't read as key presses
    gpio_pull_up(17);
    uart_init(UART_ID, BAUD_RATE);

    FiberQueue *fiberQueue = createFiberQueue();

    errorsInit();

    // An EEPROM without saved calibrations gets the defaults saved to it.
    // This function then resets the chip to start again from them, before any servo moves.
    eepromInit();

    // Initialize events early, in case some get fired during initialization
    eventsInit();
    addFiber(fiberQueue, createFiber(eventsFiber, NULL));

    MessageQueue *messageQueue = createMessageQueue();
    addFiber(fiberQueue, createConsoleFiber(messageQueue));

    StateMachine *sm = createUartStateMachine(messageQueue, fiberQueue);
    addFiber(fiberQueue, createUartInputFiber(sm));

    addFiber(fiberQueue, createBatteryFiber());

    ServoConfig servoConfig;
    if (!servoConfigLoad(servoConfig))
    {
        reset_chip();
    }

    // The servo signals come from the shift registers. They start cleared,
    // so turning their outputs on here holds every servo line low until the
    // pulses start.
    shiftRegisterInit();
    shiftRegisterOutputEnable(true);

    // Add the 6 fibers for moving the legs
    for (int i = 0; i < 6; i++)
    {
        addFiber(fiberQueue, getLegFiber(i, servoConfig[i]));
    }
    servoPulsesStart();

    sendMessage(messageQueue, "");
    sendMessage(messageQueue, "+---------------------------------+");
    sendMessage(messageQueue, "| Hexapod Initialization Complete |");
    sendMessage(messageQueue, "+---------------------------------+");
    sendMessage(messageQueue, "");
    sendMessage(messageQueue, "Press C to start calibration");
    sendMessage(messageQueue, "Press D to perform a memory dump");
    sendMessage(messageQueue, "Press R to reset");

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
