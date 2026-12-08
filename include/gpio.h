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

#define NUM_MODULES 1
#define CHAR_NOT_SUPPORTED 0xFFFFu
#define NUM_SUPPORTED_CHAR 48
 
extern uint16_t CharToStepsMap[256];
extern __code const char CharacterSet[NUM_SUPPORTED_CHAR];
 
// Interrupt and ISR
void Init_Int0(void);
void Int0_ISR(void) __interrupt(0);
 
// GPIO expander operations
uint8_t Gpio_GetGpioControlByte(uint8_t gpioId, uint8_t readOrWriteBit);
void Gpio_WriteByteCommand(uint8_t byte, uint8_t gpioId);
uint8_t Gpio_ReadByteCommand(uint8_t gpioId);
void Gpio_Init(void);
 
// Split-flap display operations
void SplitFlapDisp_Init(void);
void SplitFlapDisp_StepOnce(uint8_t gpioId, uint16_t numSteps);
void SplitFlapDisp_TestStepSequence(uint8_t gpioId);
Status_t SplitFlapDisp_HomeMotor(uint8_t gpioId);
 
void GpioTerminal_Run(void);
 
#endif