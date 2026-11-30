/*******************************************************************************
File Name: serial.h
Description: Declares serial initialization, character input, and character
			 output functions.
Author: Lilian Ma
Tools:
Compiler: SDCC
Linker: SDCC (SDLD)
Debugger: Not used
HEX conversion: packihx
*******************************************************************************/

#ifndef SERIAL_H
#define SERIAL_H

#include <stdint.h>

/**
 * SerialInit
 * @brief Configures the serial port and timer for serial communication.
 */
void SerialInit(void);
char* GetLine(void);
char CharToUpperCase(char c);

#endif
