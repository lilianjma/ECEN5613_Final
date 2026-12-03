/*******************************************************************************
File Name: gpio.c
Description: header file for gpio.c
Author: Lilian Ma
Tools:
Compiler: SDCC
Linker: SDCC (SDLD)
Debugger: Not used
HEX conversion: packihx
GPIO Expander: pcf8574an
*******************************************************************************/

#ifndef GPIO_H
#define GPIO_H

#include <stdint.h>
#include "i2c.h"

uint8_t Gpio_GetGpioControlByte(uint8_t gpioId, uint8_t readOrWriteBit);
void    Init_Int0(void);
void    Int0_ISR(void) __interrupt(0);

void Gpio_WriteByteCommand(uint8_t byte, uint8_t gpioId);
uint8_t Gpio_ReadByteCommand(uint8_t gpioId);
void SplitFlapDisp_StepSequence(uint8_t gpioId);
Status_t SplitFlapDisp_HomeMotor(uint8_t gpioId);
void StepSequenceP1(void);
void Gpio_Init(void);

void GpioTerminal_Run(void);

#endif