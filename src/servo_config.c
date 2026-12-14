#include "servo_config.h"

#include <stdint.h>
#include <string.h>

#include "eeprom.h"
#include "errors.h"

/*
 * The block is read and written as it sits in memory. That matches the
 * layout in servo_config.h because the structs have no padding and both the
 * Pico and the host are little-endian.
 */
_Static_assert(sizeof(ServoCalibration) == 3 * sizeof(uint16_t), "ServoCalibration must have no padding");
_Static_assert(SERVO_CONFIG_BLOCK_SIZE == sizeof(uint16_t) + sizeof(ServoConfig),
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
        memcpy(config, block.servos, sizeof(ServoConfig));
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
    ServoConfigBlock block = {.header = SERVO_CONFIG_HEADER};
    memcpy(block.servos, config, sizeof(ServoConfig));
    if (!eepromWrite(SERVO_CONFIG_ADDRESS, &block, SERVO_CONFIG_BLOCK_SIZE))
    {
        errorSet(ERROR_EEPROM);
        return false;
    }
    return true;
}
