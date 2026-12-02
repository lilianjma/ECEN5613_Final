/*******************************************************************************
File Name: split_flap_display.c
Description: Provides serial controls for the split-flap display.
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
#include <stdbool.h>
#include "final_common.h"
#include "i2c.h"
#include "serial.h"
#include "gpio.h"
#include "split_flap_display.h"

#define NUMBER_OF_MODULES           (1u)
#define NUM_SUPPORTED_CHAR          (48u)
#define CHAR_NOT_SUPPORTED          (0xFFFFu)
#define NUM_ASCII                    (256u)

#define HALL_PIN                     (4u)
#define HALL_SENSOR_MAG_NOT_DETECTED (1u << HALL_PIN)
#define MOTOR_SEQUENCE_LEN           (8u)
#define MOTOR_DELAY_MS               (2u)
#define MOTOR_STEPS_REV              (2048u * 2u)

uint8_t ModuleCurrStepPosition[NUMBER_OF_MODULES];

uint16_t CharToPositionMap[NUM_ASCII];

char CharacterSet[48] = {
    'A','B','C','D','E','F','G','H','I','J',
    'K','L','M','N','O','P','Q','R','S','T',
    'U','V','W','X','Y','Z','0','1','2','3',
    '4','5','6','7','8','9', '\'',':','/','?',
    '!','.','-','$','@','#','%',' '
};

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
  0x6,  // 0110
  0x2,  // 0010
  0x3,  // 0011
  0x1,  // 0001
  0x9   // 1001
};

char* characterBuffer = NULL;

static void SplitFlapDisp_WriteString(void);
static Status_t SplitFlapDisp_HomeMotor(uint8_t gpioId);
static void SplitFlapDisp_HomeAllMotors(void);
static void SplitFlapDisp_Rotate(uint8_t gpioId, uint16_t numPositions);
static uint16_t SplitFlapDisp_CalculateNumSteps(char c);
static uint8_t SplitFlapDisp_IsCharSupported(char c);
static void SplitFlapDisp_DisplayChar(char c, uint8_t row, uint8_t col);
static bool SplitFlapDisp_IsMagnetDetected(uint8_t gpioId);

/**
 * SplitFlapDisp_Run
 * @brief Runs the serial terminal controls for the split-flap display.
 */
void SplitFlapDisp_Run(void)
{
    char command;

    // printf_tiny("\x1b[2J\x1b[H");
    printf_tiny("\r\n--------------------------------------------------------------\r\n");
    printf_tiny("|                 SPLIT FLAP DISPLAY CONTROL                |\r\n");
    printf_tiny("--------------------------------------------------------------\r\n");

    while (1)
    {
        printf_tiny("[W]rite  [H]ome all modules  [Q]uit\r\n>>> ");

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
                printf_tiny("\nInvalid option.\r\n");
                break;
        }
    }
}

////////////////////////////////////////////////////////////////////////////////
//                           SET CHAR FUNCTIONS                               //
////////////////////////////////////////////////////////////////////////////////

static void SplitFlapDisp_Rotate(uint8_t gpioId, uint16_t numSteps)
{
    DEBUG_PRINT("SplitFlapDisp_Rotate: gpioId %u, numSteps %u\r\n", (unsigned int)gpioId, (unsigned int)numSteps);

    uint16_t stepIndex = ModuleCurrStepPosition[gpioId] + 1;

    for (uint32_t s = stepIndex; s < numSteps + stepIndex; s++)
    {
        uint8_t pattern = steps[s % MOTOR_SEQUENCE_LEN];

        Gpio_WriteByteCommand(pattern, gpioId);

        DelayMs(2);
    }

    ModuleCurrStepPosition[gpioId] = (numSteps + stepIndex - 1)% MOTOR_SEQUENCE_LEN;
}

/**
 * @return numberSteps to rotate
 */
static uint16_t SplitFlapDisp_CalculateNumSteps(char c)
{
    uint32_t charPosition = CharToPositionMap[c];

    uint32_t totalSteps = MOTOR_STEPS_REV / NUM_SUPPORTED_CHAR * charPosition;

    return totalSteps;
}

static uint8_t SplitFlapDisp_IsCharSupported(char c)
{
    if (CharToPositionMap[(uint8_t)c] == CHAR_NOT_SUPPORTED)
    {
        return 0;
    }
    return 1u;
}

static void SplitFlapDisp_DisplayChar(char c, uint8_t row, uint8_t col)
{
    DEBUG_PRINT("SplitFlapDisp_DisplayChar: char %c, row %u, col %u\r\n", c, (unsigned int)row, (unsigned int)col);
    uint8_t gpioId = row + col;
    uint8_t moduleIndex = col;

    if (moduleIndex >= NUMBER_OF_MODULES)
    {
        printf_tiny("No display module is configured for column %u.\r\n", (unsigned int)col);
        return;
    }

    if (SplitFlapDisp_IsCharSupported(c) == 0)
    {
        printf_tiny("Char not supported.\r\n");
        // return;
    }

    // Liliantodo: comment this out before testing for incremenntal integration.
    // Status_t status = SplitFlapDisp_HomeMotor(gpioId);
    // if (status != SUCCESS)
    // {
    //     printf_tiny("Failed to home motor for module %u.\r\n", (unsigned int)moduleIndex);
    //     return;
    // }

    uint16_t numSteps = SplitFlapDisp_CalculateNumSteps(c);

    SplitFlapDisp_Rotate(gpioId, numSteps);
}

/**
 * SplitFlapDisp_WriteString
 */
static void SplitFlapDisp_WriteString(void)
{
    DEBUG_PRINT("SplitFlapDisp_WriteString\r\n");

    uint8_t stringLength = 1;
    uint8_t row = 0;

    characterBuffer = GetLine();

    // Display each character
    for(int i = 0; i < stringLength; i++)
    {
        char c = CharToUpperCase(*(characterBuffer+i));

        SplitFlapDisp_DisplayChar(c, row, i);
    }

}

void SplitFlapDisp_Init(void)
{
    // init all char as non existant
    for (uint16_t i = 0; i < NUM_ASCII; i++)
    {
        CharToPositionMap[i] = CHAR_NOT_SUPPORTED;
    }

    printf_tiny("SplitFlapDisp_Init: initialized CharToPositionMap\r\n");
    // init the existing char, each char correlates to a position number [0,NUM_SUPPORTED_CHAR)
    for (uint16_t i = 0; i < NUM_SUPPORTED_CHAR; i++)
    {
        printf_tiny("CharacterSet[%u] = %c\r\n", (unsigned int)i, CharacterSet[i]);
        uint8_t mapIndex = (uint8_t)CharacterSet[i];

        CharToPositionMap[mapIndex] = i;
    }

    // Liliantodo: comment this out before testing for incremenntal integration.
    // for (uint8_t i = 0; i < NUMBER_OF_MODULES; i++)
    // {
    //     SplitFlapDisp_HomeMotor(i);
    // }
}

////////////////////////////////////////////////////////////////////////////////
//                         HALL SENSOR FUNCTIONS                              //
////////////////////////////////////////////////////////////////////////////////

static bool SplitFlapDisp_IsMagnetDetected(uint8_t gpioId)
{
    // return true if the hall pulls it low
    bool result = (uint8_t)((Gpio_ReadByteCommand(gpioId) & HALL_SENSOR_MAG_NOT_DETECTED) == 0);

    if (result != false)
    {
        DEBUG_PRINT("SplitFlapDisp_IsMagnetDetected: gpioId %u\r\n", (unsigned int)gpioId);
    }

    return result;
}

static Status_t SplitFlapDisp_HomeMotor(uint8_t gpioId)
{
    // uint16_t timeout = 0;

    printf_tiny("Homing motor...\r\n");

    // If sensor is already active, move until released
    while (SplitFlapDisp_IsMagnetDetected(gpioId) == true)
    {
        SplitFlapDisp_Rotate(gpioId, 1);

        // if (++timeout >= MOTOR_STEPS_REV)
        // {
        //     printf_tiny("Homing failed: sensor stuck active.\r\n");
        //     return FAILURE;
        // }
    }

    // timeout = 0;

    // Rotate until magnet is detected
    while (SplitFlapDisp_IsMagnetDetected(gpioId) == false)
    {
        SplitFlapDisp_Rotate(gpioId, 1);

        // if (++timeout >= MOTOR_STEPS_REV)
        // {
        //     printf_tiny("Homing failed: magnet not found.\r\n");
        //     return FAILURE;
        // }
    }

    ModuleCurrStepPosition[0] = 0;

    return SUCCESS;
}

static void SplitFlapDisp_HomeAllMotors(void)
{
    for (uint8_t i = 0; i < NUMBER_OF_MODULES; i++)
    {
        if (SplitFlapDisp_HomeMotor(i) != SUCCESS)
        {
            return;
        }

        ModuleCurrStepPosition[i] = 0;
    }

    printf_tiny("Done homing all motors!\r\n");
}