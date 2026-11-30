/*******************************************************************************
File Name: main.c
Description: Initializes peripherals and provides the main serial terminal menu.
Author: Lilian Ma
Tools:
Compiler: SDCC
Linker: SDCC (SDLD)
Debugger: Not used
HEX conversion: packihx
*******************************************************************************/

#include "final_conmmon.h"
#include "clock.h"
#include "i2c.h"
#include "lcd.h"
#include "serial.h"
#include "gpio.h"

/**
 * main
 * @brief Initializes peripherals and runs the main serial terminal menu.
 */
void main(void)
{
    char command;

    // Initialize peripherals
    SerialInit();
    DEBUG_PRINT("Serial port initialized.\n");

    I2c_Init();
    DEBUG_PRINT("I2C initialized.\n");

    Lcd_Init();
    DEBUG_PRINT("LCD initialized.\n");

    Init_Int0();
    DEBUG_PRINT("Gpio interrupt initialized.\n");

    while (1)
    {
        printf("\n----------------------------------------------------------\n");
        printf("|             ECEN 5613 LAB 4 - SERIAL TERMINAL          |\n");
        printf("----------------------------------------------------------\n");

        printf("\n[1] EEPROM  [2] LCD  [3] Split Flap Display  [D] Debug\n>>> ");

        command = GetCommandChar();

        if (command == '\0')
        {
            continue;
        }

        switch (command)
        {
            case '1':
                EepromTerminal_Run();
                break;
            case '2':
                LcdTerminal_Run();
                break;
            case '3':
                SplitFlapDisp_Run();
                break;
            case 'd':
            case 'D':
                if (ToggleDebugPrint() != 0u)
                {
                    printf("\nDebug print enabled.\n");
                }
                else
                {
                    printf("\nDebug print disabled.\n");
                }
                break;
            default:
                printf("\nInvalid selection.\n");
                break;
        }
    }
}
