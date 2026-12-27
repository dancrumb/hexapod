#ifndef SERVO_CONFIG_H
#define SERVO_CONFIG_H

#include <stdbool.h>
#include <stdint.h>

#include "fibers/move_leg.h"

/**
 * The calibration of every servo, kept in the EEPROM (eeprom.h) so it
 * survives a power cycle.
 *
 * It's stored from address 0 as SERVO_CONFIG_BLOCK_SIZE bytes, every value
 * two bytes, low byte first:
 *
 * - SERVO_CONFIG_HEADER, which marks the block as saved
 * - the calibrations: each leg in turn, each joint in JointId order, and
 *   each calibration as minus90_uS, center_uS and plus90_uS
 * - servoConfigChecksum() of the calibrations
 */
typedef ServoCalibration ServoConfig[6][JOINT_COUNT];

#define SERVO_CONFIG_HEADER 0x5A5A

typedef struct ServoConfigBlock
{
    uint16_t header;
    ServoConfig servos;
    uint16_t checksum;
} ServoConfigBlock;

#define SERVO_CONFIG_BLOCK_SIZE sizeof(ServoConfigBlock)

/**
 * The CRC-16/CCITT-FALSE of the calibrations, as they're stored
 */
uint16_t servoConfigChecksum(const ServoConfig config);

/**
 * Whether a block's calibrations can be used: the checksum matches, and
 * every servo's widths are from SERVO_MIN_WIDTH_uS to SERVO_MAX_WIDTH_uS
 * with an end on each side of the centre. Doesn't check the header.
 */
bool servoConfigValid(const ServoConfigBlock *block);

/**
 * Reads the saved block from the EEPROM into block, as it is: the header
 * may not be SERVO_CONFIG_HEADER, and the calibrations may not be valid.
 * Changes nothing, and returns false if the EEPROM doesn't respond.
 * eepromInit() must be called first.
 */
bool servoConfigRead(ServoConfigBlock *const block);

/**
 * Reads the servo calibrations from the EEPROM into config, and returns
 * whether config is ready to use. eepromInit() and errorsInit() must be
 * called first.
 *
 * A block without the header has never been saved: a blank EEPROM reads as
 * all 0x00 or all 0xFF. Then this saves the defaults (MINUS90_uS,
 * CENTER_POINT_uS and PLUS90_uS for every servo) and returns false: the
 * caller should reset, so the chip starts again and loads them.
 *
 * If the block has the header but isn't valid, this sets ERROR_CALIBRATION
 * (errors.h), puts the defaults in config and returns true. It leaves the
 * block as it is, so that a dump can show it.
 *
 * If the EEPROM doesn't respond to the read, or to saving the defaults, this
 * sets ERROR_EEPROM (errors.h), puts the defaults in config and returns true,
 * so the hexapod can still run.
 */
bool servoConfigLoad(ServoConfig config);

/**
 * Saves the servo calibrations to the EEPROM, with the header, and returns
 * whether it worked. If it did, this clears ERROR_CALIBRATION. If the EEPROM
 * doesn't respond, or doesn't finish storing the block, it sets ERROR_EEPROM
 * (errors.h). eepromInit() and errorsInit() must be called first.
 */
bool servoConfigSave(const ServoConfig config);

#endif
