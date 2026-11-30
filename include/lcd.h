/*******************************************************************************
File Name: lcd.h
Description: Header for lcd.c
Author: Lilian Ma
Tools:
Compiler: SDCC
Linker: SDCC (SDLD)
Debugger: Not used
HEX conversion: packihx
*******************************************************************************/

#ifndef LCD_H
#define LCD_H

#include <stdint.h>
#include "i2c.h"
#include "final_conmmon.h"


// When RS and R/W are 0
typedef enum
{
    CLEAR_DISPLAY,                  // Bit 0
    RETURN_HOME,                    // Bit 1
    ENTRY_MODE_SET,                 // Bit 2
    DISPLAY_ON_OFF_CONTROL,         // Bit 3
    CURSOR_DISPLAY_SHIFT,           // Bit 4
    FUNCTION_SET,                   // Bit 5
    SET_CGRAM_ADDRESS,              // Bit 6
    SET_DDRAM_ADDRESS,              // Bit 7
} LcdCommandCodes_t;

typedef struct
{
    uint8_t reserved : 2;   // Bit[1:0] = 0
    uint8_t font : 1;       // Bit[2] = 0 for 5x8 dots, 1 for 5x10 dots
    uint8_t lines : 1;      // Bit[3] = 0 for 1 line, 1 for 2 lines
    uint8_t dataLength : 1; // Bit[4] = 0 for 4-bit interface, 1 for 8-bit interface
    uint8_t command : 3;    // Bit[7:5] = SET_BIT(FUNCTION_SET)
} LcdFunctionSet_t;

/**
 * LcdTerminal_Run
 * @brief Displays the LCD test message.
 */
void LcdTerminal_Run(void);

/**
 * Lcd_Init
 * @brief Initializes the LCD using the HD44780U initialization sequence.
 */
void Lcd_Init(void);

/**
 * Lcd_BusyWait
 * @brief Waits until the LCD controller is ready to accept another command.
 */
void Lcd_BusyWait(void);

/**
 * Lcd_GotoAddress
 * @brief Sets the cursor to the specified LCD DDRAM address.
 * @param addr LCD DDRAM address.
 */
void Lcd_GotoAddress(uint8_t addr);

/**
 * Lcd_GotoXY
 * @brief Sets the cursor to a zero-based row and column on the 16x4 LCD.
 * @param row LCD row in the range 0-3.
 * @param column LCD column in the range 0-15.
 */
void Lcd_GotoXY(uint8_t row, uint8_t column);

/**
 * Lcd_GetCursorPosition
 * @brief Gets the tracked LCD cursor position.
 * @param row Receives the zero-based cursor row.
 * @param column Receives the zero-based cursor column.
 */
void Lcd_GetCursorPosition(uint8_t *row, uint8_t *column);

/**
 * Lcd_PutCharacter
 * @brief Writes a character at the current LCD cursor position.
 * @param character Character to write.
 */
void Lcd_PutCharacter(char character);

/**
 * Lcd_PutString
 * @brief Writes a null-terminated string starting at the current cursor position.
 * @param string Null-terminated string to write.
 */
void Lcd_PutString(char *string);

/**
 * Lcd_Clear
 * @brief Clears the LCD display.
 */
void Lcd_Clear(void);

/**
 * Lcd_ReturnHome
 * @brief Returns the cursor to the home position.
 */
void Lcd_ReturnHome(void);

/**
 * Lcd_DumpRam
 * @brief Prints all DDRAM and CGRAM bytes to the serial terminal in hex.
 */
void Lcd_DumpRam(void);

/**
 * Lcd_CreateChar
 * @brief Creates a 5x8 custom character in CGRAM.
 * @param ccode Character code in the range 0-7.
 * @param row_vals Eight row values; only bits 0-4 are used.
 */
void Lcd_CreateChar(unsigned char ccode, unsigned char row_vals[]);


#endif