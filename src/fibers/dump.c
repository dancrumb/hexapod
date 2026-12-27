#include "dump.h"

#include <stdio.h>
#include <stdlib.h>

#include "pico/stdlib.h"
#include "servo_config.h"
#include "fibers/battery.h"
#include "fibers/move_leg.h"

#define LEG_COUNT (sizeof(legs) / sizeof(legs[0]))
#define LINE_SIZE 64

static const char *const JOINT_NAMES[JOINT_COUNT] = {
    [HIP] = "hip",
    [KNEE] = "knee",
    [ANKLE] = "ankle",
};

static const char *const SPEED_NAMES[JOINT_SPEED_COUNT] = {
    [SPEED_SLOW] = "slow",
    [SPEED_NORMAL] = "normal",
    [SPEED_FAST] = "fast",
    [SPEED_FULL] = "full",
};

static void dumpBattery(MessageQueue *const messages)
{
    char line[LINE_SIZE];
    int32_t taps[BATTERY_CELL_COUNT];

    sendMessage(messages, "");
    sendMessage(messages, "Battery (mV)");
    if (!batteryTapVoltages(taps))
    {
        sendMessage(messages, "Not measured yet");
        return;
    }

    // The balance lead's voltages from ground are what the ADC measures, so
    // show them too, to compare with a multimeter
    sendMessage(messages, "Cell  Voltage  From ground");
    int32_t below = 0;
    for (int i = 0; i < BATTERY_CELL_COUNT; i++)
    {
        snprintf(line, sizeof(line), "%4d  %7d  %11d", i + 1, (int)(taps[i] - below), (int)taps[i]);
        sendMessage(messages, line);
        below = taps[i];
    }
}

static void dumpStates(MessageQueue *const messages)
{
    char line[LINE_SIZE];

    sendMessage(messages, "");
    sendMessage(messages, "Servo states (pulse widths in us)");
    sendMessage(messages, "Leg  Joint  Output  Current  Target  Speed");
    for (size_t leg = 0; leg < LEG_COUNT; leg++)
    {
        for (size_t joint = 0; joint < JOINT_COUNT; joint++)
        {
            const JointState *state = &legs[leg][joint];
            hard_assert(state->speed < JOINT_SPEED_COUNT);
            snprintf(line, sizeof(line), "%3u  %-5s  Q%-5u  %7u  %6u  %s",
                     (unsigned)leg, JOINT_NAMES[joint], state->pin,
                     state->current, state->target, SPEED_NAMES[state->speed]);
            sendMessage(messages, line);
        }
    }
}

static void dumpCalibrations(MessageQueue *const messages)
{
    char line[LINE_SIZE];

    sendMessage(messages, "");
    sendMessage(messages, "Servo calibrations (pulse widths in us)");
    sendMessage(messages, "Leg  Joint  -90 deg  Centre  +90 deg");
    for (size_t leg = 0; leg < LEG_COUNT; leg++)
    {
        for (size_t joint = 0; joint < JOINT_COUNT; joint++)
        {
            const ServoCalibration *calibration = &legs[leg][joint].calibration;
            snprintf(line, sizeof(line), "%3u  %-5s  %7u  %6u  %7u",
                     (unsigned)leg, JOINT_NAMES[joint], calibration->minus90_uS,
                     calibration->center_uS, calibration->plus90_uS);
            sendMessage(messages, line);
        }
    }
}

static void dumpStoredCalibrations(MessageQueue *const messages)
{
    char line[LINE_SIZE];
    ServoConfigBlock block;

    sendMessage(messages, "");
    sendMessage(messages, "Calibrations saved in EEPROM (pulse widths in us)");
    if (!servoConfigRead(&block))
    {
        sendMessage(messages, "EEPROM not responding");
    }
    else if (block.header != SERVO_CONFIG_HEADER)
    {
        snprintf(line, sizeof(line), "None saved (header is 0x%04X, not 0x%04X)", block.header,
                 SERVO_CONFIG_HEADER);
        sendMessage(messages, line);
    }
    else
    {
        if (!servoConfigValid(&block))
        {
            sendMessage(messages, "Damaged, so not in use");
        }
        sendMessage(messages, "Leg  Joint  -90 deg  Centre  +90 deg");
        for (size_t leg = 0; leg < LEG_COUNT; leg++)
        {
            for (size_t joint = 0; joint < JOINT_COUNT; joint++)
            {
                const ServoCalibration *calibration = &block.servos[leg][joint];
                snprintf(line, sizeof(line), "%3u  %-5s  %7u  %6u  %7u",
                         (unsigned)leg, JOINT_NAMES[joint], calibration->minus90_uS,
                         calibration->center_uS, calibration->plus90_uS);
                sendMessage(messages, line);
            }
        }
    }
    sendMessage(messages, "");
}

Fiber *createDumpFiber(MessageQueue *const messages)
{
    hard_assert(messages != NULL);

    return createFiber(dumpFiberHandler, messages);
}

Fiber *dumpFiberHandler(Fiber *const fiber)
{
    if (fiber == NULL)
    {
        return NULL;
    }

    MessageQueue *const messages = fiber->state;
    dumpBattery(messages);
    dumpStates(messages);
    dumpCalibrations(messages);
    dumpStoredCalibrations(messages);

    // The queue has already let go of this fiber, and nothing else will free it
    free(fiber);
    return NULL;
}
