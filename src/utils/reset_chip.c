#include "reset_chip.h";
#include "hardware/watchdog.h"

void reset_chip(void)
{
    watchdog_reboot(0, 0, 0);
    while (true)
    {
        tight_loop_contents();
    }
}