// Host-side stand-in for src/utils/reset_chip.c. The real reset_chip() waits
// forever for the reboot, which never comes on the host.
#include "utils/reset_chip.h"

void reset_chip(void)
{
}
