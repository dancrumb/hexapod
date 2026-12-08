#include "servo_pulses.h"

#include "pico/stdlib.h"
#include "pico/time.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/timer.h"

/**
 * Pins that can be attached: the ones gpio_set_mask() can reach
 */
#define PIN_COUNT 32

/**
 * Each attached pin's pulse width in µs (0 for pins not attached). The main
 * loop writes these; the alarm reads them at the start of each cycle.
 */
static volatile uint16_t widths[PIN_COUNT];

/**
 * The attached pins, one bit per pin
 */
static volatile uint32_t attached;

/**
 * The claimed hardware alarm, or -1 when the pulses aren't running
 */
static int alarmNum = -1;

/**
 * When the current cycle was due to start
 */
static uint64_t cycleStart;

/**
 * The current cycle's pulse ends, earliest first: at ends[i], the pins in
 * endMasks[i] go low. nextEnd is the first that hasn't happened yet.
 * Only the alarm callback touches these once the pulses are running.
 */
static uint64_t ends[PIN_COUNT];
static uint32_t endMasks[PIN_COUNT];
static int endCount;
static int nextEnd;

static void checkWidth(uint16_t widthUs)
{
    hard_assert(widthUs >= SERVO_MIN_WIDTH_uS && widthUs <= SERVO_MAX_WIDTH_uS);
}

void servoAttach(uint8_t pin, uint16_t widthUs)
{
    hard_assert(pin < PIN_COUNT);
    checkWidth(widthUs);

    // gpio_init() leaves the pin low
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_OUT);

    // Set the width before attaching, so the pin's first pulse has it
    widths[pin] = widthUs;
    attached |= 1u << pin;
}

void servoSetWidth(uint8_t pin, uint16_t widthUs)
{
    hard_assert(pin < PIN_COUNT);
    hard_assert(attached & (1u << pin));
    checkWidth(widthUs);

    widths[pin] = widthUs;
}

uint16_t servoGetWidth(uint8_t pin)
{
    hard_assert(pin < PIN_COUNT);
    return widths[pin];
}

/**
 * Starts a cycle's pulses: raises every attached pin and works out when each
 * goes low again. The widths are sorted before the pins go high, so the time
 * the sort takes isn't added to any pulse.
 */
static void __not_in_flash_func(beginPulses)(void)
{
    uint16_t sortedWidths[PIN_COUNT];
    const uint32_t pins = attached;

    endCount = 0;
    for (unsigned int pin = 0; pin < PIN_COUNT; pin++)
    {
        if (!(pins & (1u << pin)))
        {
            continue;
        }

        const uint16_t width = widths[pin];
        int i = 0;
        while (i < endCount && sortedWidths[i] < width)
        {
            i++;
        }

        if (i < endCount && sortedWidths[i] == width)
        {
            endMasks[i] |= 1u << pin;
            continue;
        }

        for (int j = endCount; j > i; j--)
        {
            sortedWidths[j] = sortedWidths[j - 1];
            endMasks[j] = endMasks[j - 1];
        }
        sortedWidths[i] = width;
        endMasks[i] = 1u << pin;
        endCount++;
    }

    gpio_set_mask(pins);
    const uint64_t rise = time_us_64();
    for (int i = 0; i < endCount; i++)
    {
        ends[i] = rise + sortedWidths[i];
    }
    nextEnd = 0;
}

/**
 * Handles every pulse edge that is due, then sets the alarm for the next
 * one: the next pulse end or, once they've all happened, the next cycle.
 * If that time passes before the alarm can be set, it handles that edge too.
 *
 * It checks the time rather than assuming the alarm it set has gone off, so
 * an early or extra call does no harm.
 */
static void __not_in_flash_func(onAlarm)(uint alarm)
{
    for (;;)
    {
        const uint64_t now = time_us_64();
        uint64_t target;

        if (nextEnd < endCount)
        {
            if (now >= ends[nextEnd])
            {
                gpio_clr_mask(endMasks[nextEnd]);
                nextEnd++;
                continue;
            }
            target = ends[nextEnd];
        }
        else
        {
            const uint64_t nextCycle = cycleStart + SERVO_CYCLE_uS;
            if (now >= nextCycle)
            {
                // Cycles keep to a fixed rate, unless one is more than a whole
                // cycle late: then they're counted again from now.
                cycleStart = (now - nextCycle >= SERVO_CYCLE_uS) ? now : nextCycle;
                beginPulses();
                continue;
            }
            target = nextCycle;
        }

        const bool missed = hardware_alarm_set_target(alarm, from_us_since_boot(target));
        if (!missed)
        {
            return;
        }
    }
}

void servoPulsesStart(void)
{
    hard_assert(alarmNum < 0);

    alarmNum = hardware_alarm_claim_unused(true);
    // Other interrupts would delay the ends of pulses, so this one goes first
    irq_set_priority(hardware_alarm_get_irq_num(alarmNum), PICO_HIGHEST_IRQ_PRIORITY);
    hardware_alarm_set_callback(alarmNum, onAlarm);

    endCount = 0;
    nextEnd = 0;
    cycleStart = time_us_64();
    hardware_alarm_set_target(alarmNum, from_us_since_boot(cycleStart + SERVO_CYCLE_uS));
}

void servoPulsesStop(void)
{
    if (alarmNum >= 0)
    {
        hardware_alarm_cancel(alarmNum);
        hardware_alarm_set_callback(alarmNum, NULL);
        hardware_alarm_unclaim(alarmNum);
        alarmNum = -1;
    }

    gpio_clr_mask(attached);
    attached = 0;
    for (int pin = 0; pin < PIN_COUNT; pin++)
    {
        widths[pin] = 0;
    }
    endCount = 0;
    nextEnd = 0;
}
