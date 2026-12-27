#include "servo_config.h"

#include <stdint.h>
#include <string.h>

#include "eeprom.h"
#include "errors.h"
#include "servo_pulses.h"

/*
 * The block is read and written as it sits in memory. That matches the
 * layout in servo_config.h because the structs have no padding and both the
 * Pico and the host are little-endian.
 */
_Static_assert(sizeof(ServoCalibration) == 3 * sizeof(uint16_t), "ServoCalibration must have no padding");
_Static_assert(SERVO_CONFIG_BLOCK_SIZE == sizeof(uint16_t) + sizeof(ServoConfig) + sizeof(uint16_t),
               "ServoConfigBlock must have no padding");
_Static_assert(SERVO_CONFIG_BLOCK_SIZE <= EEPROM_SIZE, "The servo config must fit in the EEPROM");

#define SERVO_CONFIG_ADDRESS 0

static void fillDefaults(ServoConfig config)
{
    for (size_t leg = 0; leg < 6; leg++)
    {
        for (size_t joint = 0; joint < JOINT_COUNT; joint++)
        {
            config[leg][joint] = (ServoCalibration){
                .minus90_uS = MINUS90_uS,
                .center_uS = CENTER_POINT_uS,
                .plus90_uS = PLUS90_uS,
            };
        }
    }
}

uint16_t servoConfigChecksum(const ServoConfig config)
{
    const uint8_t *bytes = (const uint8_t *)config;
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < sizeof(ServoConfig); i++)
    {
        crc ^= (uint16_t)(bytes[i] << 8);
        for (int bit = 0; bit < 8; bit++)
        {
            crc = (uint16_t)((crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1);
        }
    }
    return crc;
}

static bool inServoRange(const uint16_t width)
{
    return width >= SERVO_MIN_WIDTH_uS && width <= SERVO_MAX_WIDTH_uS;
}

static bool calibrationValid(const ServoCalibration *const calibration)
{
    const uint16_t minus90 = calibration->minus90_uS;
    const uint16_t centre = calibration->center_uS;
    const uint16_t plus90 = calibration->plus90_uS;

    // Either end can be the lower one: a reversed servo has minus90_uS above
    // its centre
    const bool centreBetweenEnds = (minus90 < centre && centre < plus90) || (plus90 < centre && centre < minus90);
    return inServoRange(minus90) && inServoRange(plus90) && centreBetweenEnds;
}

bool servoConfigValid(const ServoConfigBlock *const block)
{
    if (block->checksum != servoConfigChecksum(block->servos))
    {
        return false;
    }
    for (size_t leg = 0; leg < 6; leg++)
    {
        for (size_t joint = 0; joint < JOINT_COUNT; joint++)
        {
            if (!calibrationValid(&block->servos[leg][joint]))
            {
                return false;
            }
        }
    }
    return true;
}

bool servoConfigRead(ServoConfigBlock *const block)
{
    return eepromRead(SERVO_CONFIG_ADDRESS, block, SERVO_CONFIG_BLOCK_SIZE);
}

bool servoConfigLoad(ServoConfig config)
{
    ServoConfigBlock block;
    if (!servoConfigRead(&block))
    {
        errorSet(ERROR_EEPROM);
        fillDefaults(config);
        return true;
    }

    if (block.header == SERVO_CONFIG_HEADER)
    {
        if (servoConfigValid(&block))
        {
            memcpy(config, block.servos, sizeof(ServoConfig));
        }
        else
        {
            errorSet(ERROR_CALIBRATION);
            fillDefaults(config);
        }
        return true;
    }

    fillDefaults(block.servos);
    if (!servoConfigSave(block.servos))
    {
        // Resetting would only find the block unsaved again
        fillDefaults(config);
        return true;
    }
    return false;
}

bool servoConfigSave(const ServoConfig config)
{
    ServoConfigBlock block = {.header = SERVO_CONFIG_HEADER, .checksum = servoConfigChecksum(config)};
    memcpy(block.servos, config, sizeof(ServoConfig));
    if (!eepromWrite(SERVO_CONFIG_ADDRESS, &block, SERVO_CONFIG_BLOCK_SIZE))
    {
        errorSet(ERROR_EEPROM);
        return false;
    }
    errorClear(ERROR_CALIBRATION);
    return true;
}
