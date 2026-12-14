#include "servo_pulses.h"

#include "pico/stdlib.h"
#include "pico/time.h"
#include "hardware/irq.h"
#include "hardware/timer.h"

#include "shift_register/shift_register.h"

/**
 * Outputs that can be attached: one per shift register output
 */
#define OUTPUT_COUNT SHIFT_REGISTER_BITS

/**
 * Each attached output's pulse width in µs (0 for outputs not attached). The
 * main loop writes these; the alarm reads them at the start of each cycle.
 */
static volatile uint16_t widths[OUTPUT_COUNT];

/**
 * The attached outputs, one bit per output
 */
static volatile uint32_t attached;

/**
 * The outputs that are high: the last frame written to the shift registers
 */
static uint32_t high;

/**
 * The claimed hardware alarm, or -1 when the pulses aren't running
 */
static int alarmNum = -1;

/**
 * When the current cycle was due to start
 */
static uint64_t cycleStart;

/**
 * The current cycle's pulse ends, earliest first: at ends[i], the outputs in
 * endMasks[i] go low. nextEnd is the first that hasn't happened yet.
 * Only the alarm callback touches these once the pulses are running.
 */
static uint64_t ends[OUTPUT_COUNT];
static uint32_t endMasks[OUTPUT_COUNT];
static int endCount;
static int nextEnd;

static void checkWidth(uint16_t widthUs)
{
    hard_assert(widthUs >= SERVO_MIN_WIDTH_uS && widthUs <= SERVO_MAX_WIDTH_uS);
}

/**
 * Makes the outputs in mask high and the rest low
 */
static void __not_in_flash_func(setOutputs)(uint32_t mask)
{
    high = mask;
    shiftRegisterWrite(high);
}

void servoAttach(uint8_t output, uint16_t widthUs)
{
    hard_assert(output < OUTPUT_COUNT);
    checkWidth(widthUs);

    // Set the width before attaching, so the output's first pulse has it.
    // Unattached outputs are low, so it stays low until the next cycle.
    widths[output] = widthUs;
    attached |= 1u << output;
}

void servoSetWidth(uint8_t output, uint16_t widthUs)
{
    hard_assert(output < OUTPUT_COUNT);
    hard_assert(attached & (1u << output));
    checkWidth(widthUs);

    widths[output] = widthUs;
}

uint16_t servoGetWidth(uint8_t output)
{
    hard_assert(output < OUTPUT_COUNT);
    return widths[output];
}

/**
 * Starts a cycle's pulses: raises every attached output and works out when
 * each goes low again. The widths are sorted before the outputs go high, so
 * the time the sort takes isn't added to any pulse.
 */
static void __not_in_flash_func(beginPulses)(void)
{
    uint16_t sortedWidths[OUTPUT_COUNT];
    const uint32_t outputs = attached;

    endCount = 0;
    for (unsigned int output = 0; output < OUTPUT_COUNT; output++)
    {
        if (!(outputs & (1u << output)))
        {
            continue;
        }

        const uint16_t width = widths[output];
        int i = 0;
        while (i < endCount && sortedWidths[i] < width)
        {
            i++;
        }

        if (i < endCount && sortedWidths[i] == width)
        {
            endMasks[i] |= 1u << output;
            continue;
        }

        for (int j = endCount; j > i; j--)
        {
            sortedWidths[j] = sortedWidths[j - 1];
            endMasks[j] = endMasks[j - 1];
        }
        sortedWidths[i] = width;
        endMasks[i] = 1u << output;
        endCount++;
    }

    setOutputs(outputs);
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
    // Outputs whose pulses are due to end. Every end that is due, or due
    // before this frame could be latched, goes out in one frame. Any end
    // after that comes once this frame has latched, so frames don't queue.
    uint32_t ending = 0;

    for (;;)
    {
        const uint64_t now = time_us_64();
        uint64_t target;

        if (nextEnd < endCount && ends[nextEnd] < now + SHIFT_REGISTER_FRAME_uS)
        {
            ending |= endMasks[nextEnd];
            nextEnd++;
            continue;
        }

        if (ending)
        {
            setOutputs(high & ~ending);
            ending = 0;
        }

        if (nextEnd < endCount)
        {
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

    setOutputs(0);
    attached = 0;
    for (int output = 0; output < OUTPUT_COUNT; output++)
    {
        widths[output] = 0;
    }
    endCount = 0;
    nextEnd = 0;
}
