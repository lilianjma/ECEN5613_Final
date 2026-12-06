/*******************************************************************************
File Name: gpio.c
Description: Provides a terminal interface for interacting with the GPIO and
             other necessary supporting functions.
Author: Lilian Ma
Tools:
Compiler: SDCC
Linker: SDCC (SDLD)
Debugger: Not used
HEX conversion: packihx
GPIO Expander: pcf8574an
*******************************************************************************/

#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
#include "gpio.h"
#include "final_common.h"
#include "i2c.h"
#include "serial.h"

typedef enum
{
    GPIO_0,
    GPIO_1,
    GPIO_2,
    GPIO_3,
    GPIO_4,
    GPIO_5,
    GPIO_6,
    GPIO_7
} GpioId_t;

static const uint8_t motorSteps[] = {
    0x8,
    0xC,
    0x4,
    0x6,
    0x2,
    0x3,
    0x1,
    0x9
};

#define GPIO_STEP_SEQUENCE_LEN (sizeof(motorSteps) / sizeof(motorSteps[0]))
#define GPIO_TEST_STEP_COUNT   (4096u)
#define GPIO_MOTOR_STEPS_REV   (4096u)
#define GPIO_HALL_SENSOR_MASK  (0x10u)

static uint8_t currentMotorStep[8];
static void StepSequenceP1(void);
static void SplitFlapDisp_Rotate(uint8_t gpioId, uint16_t numSteps);
static void SplitFlapDisp_WriteString(void);

/**
 * GpioTerminal_Run
 * @brief Runs the serial terminal controls for the GPIO expander.
 */
void GpioTerminal_Run(void)
{
    char command;

    // printf_tiny("\x1b[2J\x1b[H");
    printf_tiny("\r\n--------------------------------------------------------------\r\n");
    printf_tiny("|                        GPIO CONTROL                       |\r\n");
    printf_tiny("|                     Device: PCF8574AN                     |\r\n");
    printf_tiny("--------------------------------------------------------------\r\n");

    while (1)
    {
        printf_tiny("[W]rite  [R]ead  [S]tep test  [Q]uit\r\n>>> ");

        command = GetCommandChar();

        if (command == '\0')
        {
            continue;
        }

        switch (command)
        {
        case 'w':
        case 'W':
        {
            printf_tiny("Input a byte to write to the gpio in decimal: \r\n");
            printf_tiny(">>> ");

            uint16_t byteToWrite = ParseDecimalValue();

            Gpio_WriteByteCommand((uint8_t)byteToWrite, GPIO_0);

            break;
        }
        case 'r':
        case 'R':
        {
            uint8_t byte = Gpio_ReadByteCommand(GPIO_0);

            printf_tiny("Byte read from GPIO expander: %u\r\n", (unsigned int)byte);

            break;
        }
        case 'h':
        case 'H':
        {
            printf_tiny("Homing GPIO expander output...\r\n");
            SplitFlapDisp_HomeMotor(GPIO_0);
            break;
        }
        case 'n':
        case 'N':
        {
            printf_tiny("Enter string to write to splitFlap display:\r\n");
            printf_tiny(">>> ");
            SplitFlapDisp_WriteString();
            break;
        }

        case 'q':
        case 'Q':
        case 'e':
        case 'E':
        {
            printf_tiny("\r\nReturning to the main menu.\r\n");
            return;
        }
        default:
        {
            printf_tiny("\r\nInvalid option.\r\n");
            break;
        }
        }
    }
}

/**
 * Gpio_GetGpioControlByte
 * @brief Builds an I2C control byte for a GPIO expander operation.
 * @param gpioId GPIO expander identifier.
 * @param readOrWriteBit I2C read or write direction bit.
 * @return GPIO expander control byte, or zero for invalid arguments.
 */
uint8_t Gpio_GetGpioControlByte(uint8_t gpioId, uint8_t readOrWriteBit)
{
    if (gpioId > 7 || readOrWriteBit > I2C_READ_BIT)
    {
        printf_tiny("ERROR: Invalid GPIO ID or read/write bit\r\n");
        return 0;
    }

    return (uint8_t)(GPIO_EXPANDER_ADDRESS_MIN | (gpioId << 1) | readOrWriteBit);
}

void Gpio_Init(void)
{
    Gpio_WriteByteCommand((0xF0 | GPIO_HALL_SENSOR_MASK), GPIO_0);
}

/**
 * Init_Int0
 * @brief Configures external interrupt 0 for the GPIO expander.
 */
void Init_Int0(void)
{
    P3_2 = 1;  // Configure INT0 pin as input
    IT0 = 1;   // 1 = edge-triggered, 0 = level-triggered
    IE0 = 0;
    EX0 = 1;   // enable INT0
    EA = 1;    // global interrupt enable
}

/**
 * Int0_ISR
 * @brief Reports GPIO expander data changes through the serial terminal.
 */
void Int0_ISR(void) __interrupt(0)
{
    printf_tiny("Hi! Data has changed in the GPIO\r\n");
}

/**
 * Gpio_WriteByteCommand
 * @brief Writes one byte to the GPIO expander.
 * @param byte Byte to write.
 * @param gpioId GPIO expander identifier.
 */
void Gpio_WriteByteCommand(uint8_t byte, uint8_t gpioId)
{
    uint8_t controlByte;
    Status_t status;

    controlByte = Gpio_GetGpioControlByte(gpioId, I2C_WRITE_BIT);

    status = I2c_GpioWriteByte(controlByte, byte);

    DEBUG_PRINT("Gpio_WriteByteCommand: gpioId %u, byte 0x%x, status %u\r\n", (unsigned int)gpioId, (unsigned int)byte, (unsigned int)status);

    if (status != SUCCESS)
    {
        printf_tiny("ERROR: GPIO expander write failed\r\n");
    }
}

/**
 * Gpio_ReadByteCommand
 * @brief Reads one byte from the GPIO expander.
 * @param gpioId GPIO expander identifier.
 * @return Read byte, or 0xFF if the I2C operation fails.
 */
uint8_t Gpio_ReadByteCommand(uint8_t gpioId)
{
    uint8_t controlByte;
    uint8_t data = 0;
    Status_t status;

    controlByte = Gpio_GetGpioControlByte(gpioId, I2C_READ_BIT);

    status = I2c_GpioReadByte(controlByte, &data);

    if (status != SUCCESS)
    {
        printf_tiny("ERROR: GPIO expander read failed\r\n");
        return 0xFF;
    }

    return data;
}

////////////////////////////////////////////////////////////////////////////////
//                           STEP MOTOR VIA I2C                                  //
////////////////////////////////////////////////////////////////////////////////
#define CHAR_NOT_SUPPORTED  MAX_UINT16
#define NUM_SUPPORTED_CHAR  48
#define NUM_MODULES         2

uint8_t ModuleAdditionalStepsToAlign[2] = {12, 12};

uint16_t CharToPositionMap[256];

char CharacterSet[NUM_SUPPORTED_CHAR] = {
    ' ','A','B','C','D','E','F','G','H','I','J',
    'K','L','M','N','O','P','Q','R','S','T',
    'U','V','W','X','Y','Z','0','1','2','3',
    '4','5','6','7','8','9', '\'',':','/','?',
    '!','.','-','$','@','#','%'
};

void SplitFlapDisp_Init(void)
{
    for (uint16_t i = 0; i < 256u; i++)
    {
        CharToPositionMap[i] = CHAR_NOT_SUPPORTED;
    }

    // Initialize the character to position mapping
    for (uint8_t i = 0; i < 48; i++)
    {
        uint8_t charIndex = (uint8_t)CharacterSet[i];

        CharToPositionMap[charIndex] = (uint16_t) (((uint32_t)GPIO_MOTOR_STEPS_REV * i) / NUM_SUPPORTED_CHAR);

        printf_tiny("CharToPositionMap[%c] = %u\r\n", CharacterSet[i], (unsigned int)CharToPositionMap[charIndex]);
    }
}

/**
 * SplitFlapDisp_StepOnce
 * @brief One step in the stepper motor sequence.
 * @param gpioId GPIO expander identifier.
 * @param stepsTaken Number of steps taken.
 */
void SplitFlapDisp_StepOnce(uint8_t gpioId, uint16_t stepsTaken)
{
    Gpio_WriteByteCommand(motorSteps[stepsTaken % GPIO_STEP_SEQUENCE_LEN] | GPIO_HALL_SENSOR_MASK, gpioId);
}

/**
 * SplitFlapDisp_TestStepSequence
 * @brief Cycles the stepper output pattern for 4096 GPIO writes.
 * @param gpioId GPIO expander identifier.
 */
void SplitFlapDisp_TestStepSequence(uint8_t gpioId)
{
    printf_tiny("Stepping GPIO expander output...\r\n");
    for (uint16_t step = 0; step < 2000; step++)
    {
        Gpio_WriteByteCommand(motorSteps[step % GPIO_STEP_SEQUENCE_LEN] | GPIO_HALL_SENSOR_MASK, gpioId);
        DelayMs(2u);
    }
    printf_tiny("GPIO expander step sequence complete.\r\n");
}

/**
 * SplitFlapDisp_HomeMotor
 * @brief Rotates the stepper motor until the hall effect sensor is detected.
 * @param gpioId GPIO expander identifier.
 * @return SUCCESS if the motor was homed successfully, FAILURE otherwise.
 */
Status_t SplitFlapDisp_HomeMotor(uint8_t gpioId)
{
    uint16_t stepsTaken = 0u;

    printf_tiny("Homing motor...\r\n");

    // If sensor is already active, move until released
    while ((Gpio_ReadByteCommand(gpioId) & GPIO_HALL_SENSOR_MASK) == 0u)
    {
        if (stepsTaken >= GPIO_MOTOR_STEPS_REV/2)
        {
            printf_tiny("Homing failed: sensor did not release within half a revolution.\r\n");
            return FAILURE;
        }

        SplitFlapDisp_StepOnce(gpioId, stepsTaken);

        stepsTaken++;
    }

    // Make sure sensor is high before starting to look for the magnet
    Gpio_WriteByteCommand((0xF0 | GPIO_HALL_SENSOR_MASK), gpioId);

    stepsTaken = 0;

    // Keep rotating until magnet detected
    while ((Gpio_ReadByteCommand(gpioId) & GPIO_HALL_SENSOR_MASK) != 0)
    {
        if (stepsTaken >= GPIO_MOTOR_STEPS_REV + GPIO_MOTOR_STEPS_REV/4)
        {
            printf_tiny("Homing failed: magnet not found within one revolution.\r\n");
            return FAILURE;
        }

        SplitFlapDisp_StepOnce(gpioId, stepsTaken);

        stepsTaken++;
    }

    DEBUG_PRINT("Homing complete. Steps taken: %u\r\n", (unsigned int)stepsTaken);

    return SUCCESS;
}

bool SplitFlapDisp_IsCharSupported(char c)
{
    uint8_t charIndex = (uint8_t)c;

    if (CharToPositionMap[charIndex] == CHAR_NOT_SUPPORTED)
    {
        return false;
    }
    return true;
}

/**
 * SplitFlapDisp_CalculateNumStepsFromHome
 * @brief Calculates the number of steps required to rotate the motor from the home position to the desired character.
 * @param c Character for which to calculate steps.
 * @return Number of steps required.
 */
uint16_t SplitFlapDisp_CalculateNumStepsFromHome(char c)
{
    uint8_t charIndex = (uint8_t)c;
    uint32_t charPosition = CharToPositionMap[charIndex];

    uint32_t totalSteps = GPIO_MOTOR_STEPS_REV / NUM_SUPPORTED_CHAR * charPosition;

    return totalSteps;
}

/**
 * SplitFlapDisp_WriteString
 * @brief Writes a string from user input to the split-flap display
 */
void SplitFlapDisp_WriteString(void)
{
    char * inputString = GetLine();
    uint16_t stringLength = GetStringLength(inputString);
    StringToUpperCase(inputString);

    // Process each character in the input string
    for (uint16_t i = 0; (i < NUM_MODULES) && (inputString[i] != '\0'); i++)
    {
        char c = inputString[i];

        // Should not happen due to GetLine() handling, but just in case
        if (c == '\r' || c == '\n')
        {
            DEBUG_PRINT("Newline character encountered. Stopping string processing.\r\n");
            return;
        }

        // Check if the character is supported
        if (SplitFlapDisp_IsCharSupported(c) == false)
        {
            printf_tiny("Char '%c' not supported. Exiting.\r\n", c);
            return;
        }

        // Home the motor before rotating to the desired character
        Status_t status = SplitFlapDisp_HomeMotor(GPIO_0);
        if (status != SUCCESS)
        {
            printf_tiny("Failed to home motor for module 0.\r\n");
            return;
        }

        // Calculate and rotate the desired number of steps from the home position
        uint16_t numSteps = SplitFlapDisp_CalculateNumStepsFromHome(c) + ModuleAdditionalStepsToAlign[i];

        DEBUG_PRINT("Rotating to character '%c' with %u steps.\r\n", c, (unsigned int)numSteps);

        for (int i = 0; i < numSteps; i++)
        {
            SplitFlapDisp_StepOnce(GPIO_0, i);
        }
    }
}
