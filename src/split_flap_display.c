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

uint8_t ModuleCurrPosition[NUMBER_OF_MODULES];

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

// Hexadecimal step sequence
// uint8_t steps[] = {
//   0x8,  // 1000
//   0xC,  // 1100
//   0x4,  // 0100
//   0x6   // 0110
// };

char* characterBuffer = NULL;

static void SplitFlapDisp_WriteString(void);
static void SplitFlapDisp_HomeAllMotors(void);
static void SplitFlapDisp_Rotate(uint8_t gpioId, uint8_t numPositions);
static uint16_t SplitFlapDisp_CalculateNumPositions(uint8_t moduleIndex, char nextChar);
static uint8_t SplitFlapDisp_IsCharSupported(char c);
static void SplitFlapDisp_DisplayChar(char c, uint8_t row, uint8_t col);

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

static void SplitFlapDisp_Rotate(uint8_t gpioId, uint8_t numPositions)
{
    uint32_t totalSteps = (uint32_t)(numPositions * MOTOR_STEPS_REV / NUM_SUPPORTED_CHAR);

    for (uint16_t s = 0; s < totalSteps; s++)
    {
        uint8_t pattern = steps[s % MOTOR_SEQUENCE_LEN];

        Gpio_WriteByteCommand(pattern, gpioId);

        DelayMs(2);
    }
}

/**
 * @return numberPositions to rotate
 */
static uint16_t SplitFlapDisp_CalculateNumPositions(uint8_t moduleIndex, char nextChar)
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

static uint8_t SplitFlapDisp_IsCharSupported(char c)
{
    if (CharToPositionMap[(uint8_t)c] == CHAR_NOT_SUPPORTED)
    {
        return 0u;
    }
    return 1u;
}

static void SplitFlapDisp_DisplayChar(char c, uint8_t row, uint8_t col)
{
    uint8_t gpioId = row + col;
    uint8_t moduleIndex = col;

    if (moduleIndex >= NUMBER_OF_MODULES)
    {
        printf_tiny("No display module is configured for column %u.\r\n", (unsigned int)col);
        return;
    }

    if (SplitFlapDisp_IsCharSupported(c) == 0u)
    {
        printf_tiny("Char not supported.\r\n");
        return;
    }

    uint8_t numPositions = SplitFlapDisp_CalculateNumPositions(moduleIndex, c);

    SplitFlapDisp_Rotate(gpioId, numPositions);
}

/**
 * SplitFlapDisp_WriteString
 */
static void SplitFlapDisp_WriteString(void)
{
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

    // init the existing char, each char correlates to a position number [0,NUM_SUPPORTED_CHAR)
    for (uint16_t i = 0; i < NUM_SUPPORTED_CHAR; i++)
    {
        uint16_t mapIndex = CharacterSet[i];

        CharToPositionMap[mapIndex] = i;
    }

    SplitFlapDisp_HomeMotor();
}

////////////////////////////////////////////////////////////////////////////////
//                         HALL SENSOR FUNCTIONS                              //
////////////////////////////////////////////////////////////////////////////////

static void SplitFlapDisp_StepMotor(uint8_t gpioId)
{
    static uint8_t stepIndex = 0;

    uint8_t pattern = steps[stepIndex] & HALL_SENSOR_MAG_NOT_DETECTED;

    Gpio_WriteByteCommand(pattern, gpioId);

    stepIndex = (stepIndex + 1) % MOTOR_SEQUENCE_LEN;

    DelayMs(MOTOR_DELAY_MS);
}

static uint8_t SplitFlapDisp_IsMagnetDetected(uint8_t gpioId)
{
    return (uint8_t)((Gpio_ReadByteCommand(gpioId) & HALL_SENSOR_MAG_NOT_DETECTED) == 0u);
}

static Status_t SplitFlapDisp_HomeMotor(uint8_t gpioId)
{
    uint16_t timeout = 0;

    printf_tiny("Homing motor...\r\n");

    // If sensor is already active, move until released
    while (SplitFlapDisp_IsMagnetDetected(gpioId) != 0u)
    {
        SplitFlapDisp_StepMotor(gpioId);

        if (++timeout >= MOTOR_STEPS_REV)
        {
            printf_tiny("Homing failed: sensor stuck active.\r\n");
            return FAILURE;
        }
    }

    timeout = 0;

    // Rotate until magnet is detected
    while (SplitFlapDisp_IsMagnetDetected(gpioId) == 0u)
    {
        SplitFlapDisp_StepMotor(gpioId);

        if (++timeout >= MOTOR_STEPS_REV)
        {
            printf_tiny("Homing failed: magnet not found.\r\n");
            return FAILURE;
        }
    }

    ModuleCurrPosition[0] = 0;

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

        ModuleCurrPosition[i] = 0;
    }

    printf_tiny("Done homing all motors!\r\n");
}