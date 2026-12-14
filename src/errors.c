#include "errors.h"

#include "hardware/gpio.h"

#include "pins.h"

static uint32_t currentErrors;

static void updateLed(void)
{
    gpio_put(ERROR_LED, currentErrors != 0);
}

void errorsInit(void)
{
    currentErrors = 0;
    gpio_init(ERROR_LED);
    gpio_set_dir(ERROR_LED, GPIO_OUT);
    updateLed();
}

void errorSet(const uint32_t errors)
{
    currentErrors |= errors;
    updateLed();
}

void errorClear(const uint32_t errors)
{
    currentErrors &= ~errors;
    updateLed();
}

uint32_t errorsGet(void)
{
    return currentErrors;
}
