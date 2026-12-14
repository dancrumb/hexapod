#ifndef CLAMP_H
#define CLAMP_H

#include <stdint.h>

uint16_t clamp16(uint16_t min, uint16_t max, uint16_t val);
uint8_t clamp8(uint8_t min, uint8_t max, uint8_t val);

#endif