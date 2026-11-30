/*******************************************************************************
File Name: eeprom_terminal.c
Description: Provides a terminal interface for interacting with the EEPROM.
Author: Lilian Ma
Tools:
Compiler: SDCC
Linker: SDCC (SDLD)
Debugger: Not used
HEX conversion: packihx
EEPROM: 24LC16B
*******************************************************************************/

#include <stdint.h>
#include <stdio.h>
#include "final_conmmon.h"
#include "i2c.h"
#include "serial.h"
#include "gpio.h"

#define NUMBER_OF_MODULES   (1)
#define NUM_SUPPORTED_CHAR      (48)
#define CHAR_NOT_SUPPORTED   (0xFFFF)
#define NUM_ASCII           (256)

#define HALL_SENSOR_MAG_NOT_DETECTED (0x10)

uint8_t ModuleCurrPosition[NUMBER_OF_MODULES];
uint16_t CharToPositionMap[NUM_ASCII];
char CharacterSet[NUM_SUPPORTED_CHAR] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789':/?!.-$@#% ";

// Stepper Motor pins: P0-3
// Hall Sensor pin: P4

// uint8_t steps[] = {
//   0x8,  // 1000
//   0xC,  // 1100
//   0x4,  // 0100
//   0x6,  // 0110
//   0x2,  // 0010
//   0x3,  // 0011
//   0x1,  // 0001
//   0x9   // 1001
// };

// Hexadecimal step sequence
uint8_t steps[] = {
  0x8,  // 1000
  0xC,  // 1100
  0x4,  // 0100
  0x6   // 0110
};

char* characterBuffer = NULL;

/**
 * EepromTerminal_Run
 * @brief Runs the serial terminal controls for the EEPROM.
 */
void SplitFlapDisp_Run(void)
{
    char command;

    // printf("\x1b[2J\x1b[H");
    printf("\n--------------------------------------------------------------\n");
    printf("|                 SPLIT FLAP DISPLAY CONTROL                |\n");
    printf("--------------------------------------------------------------\n");

    while (1)
    {
        printf("[W]rite  [H]ome all modules  [Q]uit\n>>> ");

        command = GetCommandChar();

        if (command == '\0')
        {
            continue;
        }

        switch (command)
        {
            case 'w':
            case 'W':
                SplitFlapDisp_WriteString();
                break;

            case 'h':
            case 'H':
                SplitFlapDisp_HomeAllMotors();
                break;

            case 'q':
            case 'Q':
            case 'e':
            case 'E':
                return;

            default:
                printf("\nInvalid option.\n");
                break;
        }
    }
}

////////////////////////////////////////////////////////////////////////////////
//                           SET CHAR FUNCTIONS                               //
////////////////////////////////////////////////////////////////////////////////

SplitFlapDisp_Rotate(uint8_t gpioId, uint8_t numPositions)
{
    uint32_t totalSteps = numPositions * 2048 / NUM_SUPPORTED_CHAR;

    for (int s = 0; s < totalSteps; s++)
    {
        uint8_t pattern = steps[s % 4];

        Gpio_WriteByteCommand(pattern, gpioId);

        DelayMs(2);
    }
}

/**
 * @return numberPositions to rotate
 */
uint16_t SplitFlapDisp_CalculateNumPositions(uint8_t moduleIndex, char nextChar)
{
    uint16_t numberPositions;
    uint8_t nextPosition = CharToPositionMap[nextChar];
    uint8_t currPosition = ModuleCurrPosition[moduleIndex];

    if (nextPosition < currPosition)
    {
        numberPositions = NUM_SUPPORTED_CHAR - (currPosition - nextPosition);
    }
    else
    {
        numberPositions = nextPosition - currPosition;
    }

    ModuleCurrPosition[moduleIndex] = nextPosition;

    return numberPositions;
}

static bool SplitFlapDisp_IsCharSupported(char c)
{
    if (CharToPositionMap[c] == CHAR_NOT_SUPPORTED)
    {
        return false;
    }
    return true;
}

static void SplitFlapDisp_DisplayChar(char c, uint8_t row, uint8_t col)
{
    uint8_t gpioId = row + col;
    uint8_t byte;
    Status_t status;

    // Char not supported
    if (SplitFlapDisp_IsCharSupported(c) == false)
    {
        printf("Char not supported.\n");
        return;
    }

    uint8_t numPositions = SplitFlapDisp_CalculateNumPositions(moduleIndex, c);

    SplitFlapDisp_Rotate(gpioId, numPositions);

    if (status != SUCCESS)
    {
        PrintI2cError(status);
        return;
    }

    printf("Wrote %03X: %02X\n", address, value);   
}

/**
 * SplitFlapDisp_WriteString
 */
static void SplitFlapDisp_WriteString(void)
{
    Status_t status;
    uint8_t stringLength = 1;
    uint8_t row = 0;

    characterBuffer = GetLine();

    // Display each character
    for(int i = 0; i < stringLength; i++)
    {
        char c = CharToUpperCase(*(characterBuffer+i));

        SplitFlapDisp_DisplayChar(c, row, i);
    }

    printf("Wrote %03X: %02X\n", address, value);
}

SplitFlapDisp_Init()
{
    // init all char as non existant
    for (uint16_t i = 0; i < NUM_ASCII; i++)
    {
        CharToPositionMap[i] = CHAR_NOT_SUPPORTED;
    }

    // init the existing char, each char correlates to a position number [0,NUM_SUPPORTED_CHAR)
    for (uint16_t i = 0; i < NUM_SUPPORTED_CHAR; i++)
    {
        uint16_t mapIndex = CharacterSet[i];

        CharToPositionMap[mapIndex] = i;
    }
}

////////////////////////////////////////////////////////////////////////////////
//                         HALL SENSOR FUNCTIONS                              //
////////////////////////////////////////////////////////////////////////////////

static void SplitFlapDisp_StepMotor(uint8_t gpioId)
{
    static uint8_t stepIndex = 0;

    uint8_t pattern = steps[stepIndex];

    Gpio_WriteByteCommand(pattern, gpioId);

    stepIndex = (stepIndex + 1) % MOTOR_SEQUENCE_LEN;

    DelayMs(MOTOR_DELAY_MS);
}

static bool SplitFlapDisp_HomeMotor(uint8_t gpioId)
{
    uint16_t timeout = 0;

    printf("Homing motor...\n");

    // If sensor is already active, move until released
    while (Gpio_ReadByteCommand(gpioId) != HALL_SENSOR_MAG_NOT_DETECTED)
    {
        SplitFlapDisp_StepMotor(gpioId);

        if (++timeout >= MOTOR_STEPS_REV)
        {
            printf("Homing failed: sensor stuck active.\n");
            return false;
        }
    }

    timeout = 0;

    // Rotate until magnet is detected
    while (Gpio_ReadPin(HALL_PIN, gpioId) == HALL_SENSOR_MAG_NOT_DETECTED)
    {
        SplitFlapDisp_StepMotor(gpioId);

        if (++timeout >= MOTOR_STEPS_REV)
        {
            printf("Homing failed: magnet not found.\n");
            return false;
        }
    }

    ModuleCurrPosition[0] = 0;

    return true;
}

static void SplitFlapDisp_HomeAllMotors(void)
{
    for (uint8_t i = 0; i < NUMBER_OF_MODULES; i++)
    {
        SplitFlapDisp_HomeMotor(i);

        ModuleCurrPosition[i] = 0;
    }

    printf("Done homing all motors!\n");
}