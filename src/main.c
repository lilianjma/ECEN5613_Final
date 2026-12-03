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

#include "final_common.h"
#include "i2c.h"
#include "lcd.h"
#include "serial.h"
#include "gpio.h"
// #include "split_flap_display.h"

/**
 * main
 * @brief Initializes peripherals and runs the main serial terminal menu.
 */
void main(void)
{
    char command;

    // Initialize peripherals
    SerialInit();
    DEBUG_PRINT("Serial port initialized.\r\n");

    I2c_Init();
    DEBUG_PRINT("I2C initialized.\r\n");

    Gpio_Init();
    DEBUG_PRINT("GPIO initialized.\r\n");

    Lcd_Init();
    DEBUG_PRINT("LCD initialized.\r\n");

    Init_Int0();
    DEBUG_PRINT("Gpio interrupt initialized.\r\n");

    // SplitFlapDisp_Init();

    while (1)
    {
        printf_tiny("\r\n----------------------------------------------------------\r\n");
        printf_tiny("|             ECEN 5613 LAB 4 - SERIAL TERMINAL          |\r\n");
        printf_tiny("----------------------------------------------------------\r\n");

        printf_tiny("\r\n[1] LCD  [2] Split Flap Display  [3] GPIO  [D] Debug\r\n>>> ");

        command = GetCommandChar();

        if (command == '\0')
        {
            continue;
        }

        switch (command)
        {
            case '1':
                LcdTerminal_Run();
                break;
            case '2':
                // SplitFlapDisp_Run();
                break;
            case '3':
                GpioTerminal_Run();
                break;
            case 'd':
            case 'D':
                if (ToggleDebugPrint() != 0u)
                {
                    printf_tiny("\nDebug print enabled.\r\n");
                }
                else
                {
                    printf_tiny("\nDebug print disabled.\r\n");
                }
                break;
            default:
                printf_tiny("\nInvalid selection.\r\n");
                break;
        }
    }
}
