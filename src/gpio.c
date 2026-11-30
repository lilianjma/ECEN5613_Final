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