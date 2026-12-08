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
 
// #define CHAR_NOT_SUPPORTED MAX_UINT16
// #define NUM_SUPPORTED_CHAR 48
 
uint16_t CharToStepsMap[256];
 
__code const char CharacterSet[NUM_SUPPORTED_CHAR] = {
    ' ','A','B','C','D','E','F','G','H','I', 'J',
    'K','L','M','N','O','P','Q','R','S','T',
    'U','V','W','X','Y','Z','0','1','2','3',
    '4','5','6','7','8','9', '\'',':','?',
    '!','.','-','/','$','@','#','%'
};
 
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
 
// static const uint8_t motorSteps[] = {0x9,0x1,0x3,0x2,0x6,0x4,0xC,0x8};
// #define GPIO_MOTOR_STEPS_REV   (4096u)
 
static const uint8_t motorSteps[] = { 0x9, 0x3, 0x6, 0xC };
#define GPIO_MOTOR_STEPS_REV (2048u)
 
#define GPIO_STEP_SEQUENCE_LEN (sizeof(motorSteps) / sizeof(motorSteps[0]))
#define GPIO_TEST_STEP_COUNT   (GPIO_MOTOR_STEPS_REV)
#define GPIO_HALL_SENSOR_MASK  (0x10u)
 
static uint8_t currentMotorStep[8];
static void StepSequenceP1(void);
static void SplitFlapDisp_Rotate(uint8_t gpioId, uint16_t numSteps);
static void SplitFlapDisp_WriteString(void);
static void SplitFlapDisp_RotateOneChar(uint8_t gpioId);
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
        printf_tiny("[H]ome  [D]isplay string  [Q]uit\r\n>>> ");
 
        command = GetCommandChar();
 
        if (command == '\0')
        {
            continue;
        }
 
        switch (command)
        {
        case 'h':
        case 'H':
        {
            printf_tiny("Homing GPIO expander output...\r\n");
            SplitFlapDisp_HomeMotor(GPIO_0);
            break;
        }
        case 'd':
        case 'D':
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
    DEBUG_PRINT("Hi! Data has changed in the GPIO\r\n");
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
//                           STEP MOTOR VIA I2C                               //
////////////////////////////////////////////////////////////////////////////////

#define EXTRA_STEPS_FOR_CALLIBRATION 15
uint16_t currentPosition[NUM_MODULES];

/**
 * SplitFlapDisp_Init
 * @brief Initializes the split-flap display.
 */
void SplitFlapDisp_Init(void)
{
    for (uint16_t i = 0; i < 256u; i++)
    {
        CharToStepsMap[i] = CHAR_NOT_SUPPORTED;
    }
 
    printf_tiny("Initializing character to position mapping...\r\n");
 
    // Initialize the character to position mapping
    for (uint8_t i = 0; i < NUM_SUPPORTED_CHAR; i++)
    {
        char c = CharacterSet[i];
        uint16_t steps = (uint16_t) (((uint32_t)GPIO_MOTOR_STEPS_REV * i) / NUM_SUPPORTED_CHAR);

        if (i != 0)
        {
            steps += EXTRA_STEPS_FOR_CALLIBRATION; // Add extra steps for calibration
        }
 
        CharToStepsMap[(unsigned char)c] = steps;
 
        DEBUG_PRINT("CharToStepsMap[%u] = %u, c: %u\r\n", (unsigned int)(unsigned char)c, (unsigned int)steps, (unsigned int)(unsigned char)c);
    }

    for (uint8_t i = 0; i < NUM_MODULES; i++)
    {
        SplitFlapDisp_HomeMotor(i); // Home each module
        currentPosition[i] = 0; // Initialize current position to home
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
 * SplitFlapDisp_RotateOneChar
 * @brief Rotates the split-flap display by one character.
 * @param gpioId GPIO expander identifier.
 */
static void SplitFlapDisp_RotateOneChar(uint8_t gpioId)
{
    uint16_t steps = (uint16_t) (((uint32_t)GPIO_MOTOR_STEPS_REV) / NUM_SUPPORTED_CHAR) + 1;
 
    for (uint16_t stepsTaken = 0; stepsTaken < steps; stepsTaken++)
    {
        Gpio_WriteByteCommand(motorSteps[stepsTaken % GPIO_STEP_SEQUENCE_LEN] | GPIO_HALL_SENSOR_MASK, gpioId);
    }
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
 * @brief Homes the stepper motor.
 * @param gpioId GPIO expander identifier.
 * @return Status of the homing operation.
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
 
        DEBUG_PRINT("MagDetected: stepsTaken = %u, GPIO value = 0x%x\r\n", (unsigned int)stepsTaken, (unsigned int)Gpio_ReadByteCommand(gpioId));
 
        stepsTaken++;
    }
 
    Gpio_WriteByteCommand((0xF0 | GPIO_HALL_SENSOR_MASK), gpioId);
 
    stepsTaken = 0;
    uint16_t maximumSteps = GPIO_MOTOR_STEPS_REV + GPIO_MOTOR_STEPS_REV/8;
 
    // Move until the sensor is activated or a full revolution is completed
    while (((Gpio_ReadByteCommand(gpioId) & GPIO_HALL_SENSOR_MASK) != 0) && (stepsTaken < maximumSteps))
    {
        SplitFlapDisp_StepOnce(gpioId, stepsTaken);
 
        stepsTaken++;
    }
 
    DEBUG_PRINT("Steps taken to home: %u\r\n", (unsigned int)stepsTaken);
 
    // If the sensor is still not active after a full revolution, return failure
    if (stepsTaken >= maximumSteps)
    {
        printf_tiny("Homing failed: magnet not found within one revolution.\r\n");
        return FAILURE;
    }
 
    // Move a few more steps to ensure the motor is fully homed
    // uint16_t numSteps = EXTRA_STEPS_FOR_CALLIBRATION;
 
    // for (uint16_t i = 0; i < numSteps; i++)
    // {
    //     SplitFlapDisp_StepOnce(GPIO_0, i);
    // }
 
    // DEBUG_PRINT("Homing complete. Steps taken: %u\r\n", (unsigned int)stepsTaken);

    currentPosition[gpioId] = 0; // Reset the current position after homing
 
    return SUCCESS;
}
 
/**
 * SplitFlapDisp_IsCharSupported
 * @brief Checks if a character is supported by the split-flap display.
 * @param c Character to check.
 * @return true if the character is supported, false otherwise.
 */
bool SplitFlapDisp_IsCharSupported(char c)
{
    if (CharToStepsMap[(unsigned char)c] == CHAR_NOT_SUPPORTED)
    {
        return false;
    }
    return true;
}
 
/**
 * SplitFlapDisp_WriteString
 * @brief Writes a string to the split-flap display.
 * @param void
 * @return void
 */
void SplitFlapDisp_WriteString(void)
{
    char * inputString;
    inputString = GetLine();
    StringToUpperCase(inputString);
 
    for (uint16_t i = 0; i < 1; i++)
    {
        char c = inputString[i];
 
        if (c == '\r' || c == '\n')
        {
            break;
        }
 
        // Check if the character is supported
        if (SplitFlapDisp_IsCharSupported(c) == false)
        {
            printf_tiny("Char '%c' not supported. Continuing.\r\n", (unsigned char)c);
            continue;
        }
 
        // Calculate and rotate the desired number of steps from the home position
        uint16_t numSteps = 0;
 
        if (currentPosition[i] > CharToStepsMap[(unsigned char)c])
        {
            SplitFlapDisp_HomeMotor(i);
            numSteps = CharToStepsMap[(unsigned char)c];
        }
        else
        {
            numSteps = CharToStepsMap[(unsigned char)c] - currentPosition[i];
        }

        DEBUG_PRINT("Rotating to character '%u' with %u steps.\r\n", (unsigned int)(unsigned char)c, (unsigned int)numSteps);
 
        for (uint16_t j = 0; j < numSteps; j++)
        {
            SplitFlapDisp_StepOnce(GPIO_0, j);
        }

        currentPosition[i] = CharToStepsMap[(unsigned char)c];
    }
}
 