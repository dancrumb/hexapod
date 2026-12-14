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

#endif
