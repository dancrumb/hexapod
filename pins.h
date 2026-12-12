#ifndef PINS_H
#define PINS_H

#include <stdint.h>

#define H0 0
#define K0 1
#define A0 2

#define H1 3
#define K1 4
#define A1 5

#define H2 8
#define K2 9
#define A2 10

#define H3 11
#define K3 12
#define A3 13

#define H4 18
#define K4 19
#define A4 20

#define K5 21
#define H5 22
#define A5 26

#define SR_CLOCK 3
#define SR_RCLK 4
#define SR_DATA 5
#define SR_OE_BAR 6

typedef struct JointPins
{
    uint8_t hip;
    uint8_t knee;
    uint8_t ankle;
} JointPins;

static const JointPins LEG_PINS[] = {
    {H0, K0, A0},
    {H1, K1, A1},
    {H2, K2, A2},
    {H3, K3, A3},
    {H4, K4, A4},
    {H5, K5, A5},
};

#endif
