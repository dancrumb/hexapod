#ifndef PINS_H
#define PINS_H

/*
 * GPIOs for the shift registers. The servos are on the shift register
 * outputs, not on GPIOs: see getLegFiber().
 */
#define SR_CLOCK 3
#define SR_RCLK 4
#define SR_DATA 5
#define SR_OE_BAR 6

/*
 * GPIOs for the EEPROM, on I2C1. The bus has 2k pull-ups on the board.
 */
#define EEPROM_SDA 14
#define EEPROM_SCL 15

/*
 * GPIO for the error LED, which is on while there's an error (see errors.h)
 */
#define ERROR_LED 22

/*
 * GPIOs for the LiPo's balance taps, on ADC inputs 0 to 2, each through a
 * divider. S0 is the whole pack, S1 the lower two cells and S2 the lowest.
 */
#define BATTERY_S0 26
#define BATTERY_S1 27
#define BATTERY_S2 28

#endif
