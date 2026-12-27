#include "battery.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "pico/stdlib.h"
#include "pico/time.h"
#include "hardware/adc.h"

#include "errors.h"
#include "pins.h"

/** The ADC's full scale: 12 bits, against the Pico's 3.3 V supply */
#define ADC_REFERENCE_mV 3300
#define ADC_STEPS 4096

/** With every tap below this, in mV, there's no battery */
#define NO_BATTERY_mV 1000

/**
 * A balance tap, and the divider that brings it down to the ADC's range
 */
typedef struct Tap
{
    uint8_t gpio;
    /** The resistor from the tap to the pin, in kΩ */
    uint16_t upper;
    /** The resistor from the pin to ground, in kΩ */
    uint16_t lower;
} Tap;

/**
 * The tap at the top of each cell, from cell 1 up. Each is measured from
 * ground, so it reads the total of its own cell and the ones below.
 */
static const Tap TAPS[BATTERY_CELL_COUNT] = {
    {.gpio = BATTERY_S2, .upper = 100, .lower = 240},
    {.gpio = BATTERY_S1, .upper = 220, .lower = 120},
    {.gpio = BATTERY_S0, .upper = 330, .lower = 100},
};

typedef struct BatteryState
{
    /** Each tap's ADC readings since the last check, added up */
    uint32_t sums[BATTERY_CELL_COUNT];
    uint8_t samples;
    absolute_time_t lastSample;
} BatteryState;

/** What batteryTapVoltages() returns, once tapsMeasured is true */
static int32_t tapVoltages[BATTERY_CELL_COUNT];
static bool tapsMeasured;

static int32_t tapMillivolts(const Tap *const tap, const uint32_t sum)
{
    const uint64_t scaled = (uint64_t)sum * ADC_REFERENCE_mV * (tap->upper + tap->lower);
    return (int32_t)(scaled / ((uint64_t)BATTERY_SAMPLE_COUNT * ADC_STEPS * tap->lower));
}

/** Sets the low cell in the errors, or clears it if cell is 0 */
static void reportLowCell(const uint32_t cell)
{
    const uint32_t bits = cell << ERROR_LOW_CELL_SHIFT;
    // Set before clearing, so the LED stays on if a different cell is low
    errorSet(bits);
    errorClear(ERROR_LOW_CELL_MASK & ~bits);
}

static void checkCells(const uint32_t sums[BATTERY_CELL_COUNT])
{
    bool batteryPresent = false;
    uint32_t lowestCell = 0;
    int32_t lowest = INT32_MAX;
    int32_t below = 0;

    for (uint32_t i = 0; i < BATTERY_CELL_COUNT; i++)
    {
        const int32_t tap = tapMillivolts(&TAPS[i], sums[i]);
        tapVoltages[i] = tap;
        batteryPresent = batteryPresent || tap >= NO_BATTERY_mV;

        const int32_t cell = tap - below;
        if (cell < lowest)
        {
            lowest = cell;
            lowestCell = i + 1;
        }
        below = tap;
    }
    tapsMeasured = true;

    const bool alreadyLow = (errorsGet() & ERROR_LOW_CELL_MASK) != 0;
    const int32_t threshold = alreadyLow ? CELL_RECOVERED_mV : CELL_LOW_mV;
    reportLowCell(batteryPresent && lowest < threshold ? lowestCell : 0);
}

static Fiber *batteryFiberHandler(Fiber *const fiber)
{
    hard_assert(fiber != NULL && fiber->state != NULL);
    BatteryState *state = fiber->state;

    const absolute_time_t now = get_absolute_time();
    if (absolute_time_diff_us(state->lastSample, now) < BATTERY_SAMPLE_INTERVAL_uS)
    {
        return fiber;
    }
    state->lastSample = now;

    for (int i = 0; i < BATTERY_CELL_COUNT; i++)
    {
        adc_select_input(TAPS[i].gpio - ADC_BASE_PIN);
        state->sums[i] += adc_read();
    }
    state->samples++;

    if (state->samples == BATTERY_SAMPLE_COUNT)
    {
        checkCells(state->sums);
        *state = (BatteryState){.lastSample = now};
    }

    return fiber;
}

bool batteryTapVoltages(int32_t taps[BATTERY_CELL_COUNT])
{
    if (tapsMeasured)
    {
        memcpy(taps, tapVoltages, sizeof tapVoltages);
    }
    return tapsMeasured;
}

Fiber *createBatteryFiber(void)
{
    tapsMeasured = false;
    adc_init();
    for (int i = 0; i < BATTERY_CELL_COUNT; i++)
    {
        adc_gpio_init(TAPS[i].gpio);
    }

    BatteryState *state = malloc(sizeof(BatteryState));
    hard_assert(state != NULL);
    *state = (BatteryState){.lastSample = get_absolute_time()};

    return createFiber(batteryFiberHandler, state);
}
