/*******************************************************************************
File Name: clock.c
Description: Provides timer-based elapsed-clock functionality and a terminal interface.
Author: Lilian Ma
Tools:
Compiler: SDCC
Linker: SDCC (SDLD)
Debugger: Not used
HEX conversion: packihx
*******************************************************************************/

#include <stdint.h>
#include <mcs51/8051.h>
#include <stdio.h>

#include "clock.h"
#include "final_common.h"
#include "lcd.h"
#include "serial.h"

#define CLOCK_TIMER2_TICKS_PER_10MS (9216)
#define CLOCK_TIMER2_RELOAD         (MAX_UINT16 + 1 - CLOCK_TIMER2_TICKS_PER_10MS)
#define CLOCK_LED_TOGGLE_TICKS      (50)
#define CLOCK_TENTHS_PER_SECOND     (10)
#define CLOCK_LCD_ROW               (3)
#define CLOCK_LCD_COLUMN            (9)

__sfr __at (0xC8) CLOCK_T2CON;
__sfr __at (0xCA) CLOCK_RCAP2L;
__sfr __at (0xCB) CLOCK_RCAP2H;
__sfr __at (0xCC) CLOCK_TL2;
__sfr __at (0xCD) CLOCK_TH2;
__sbit __at (0xAD) CLOCK_ET2;
__sbit __at (0xCA) CLOCK_TR2;
__sbit __at (0xCF) CLOCK_TF2;

static volatile uint8_t minutes = 0;
static volatile uint8_t seconds = 0;
static volatile uint8_t tenths = 0;
static volatile uint8_t clockRunning = 1;
static volatile uint8_t hundreths = 0;
static volatile uint8_t displayPending = 1;
static volatile uint8_t ledToggleTicks = 0;

/**
 * Clock_Init
 * @brief Configures Timer2 and starts the clock at zero.
 */
void Clock_Init(void)
{
    uint16_t reloadValue = (uint16_t)CLOCK_TIMER2_RELOAD;

    CLOCK_TR2 = 0;
    CLOCK_ET2 = 0;
    CLOCK_T2CON = 0;
    CLOCK_RCAP2H = (uint8_t)(reloadValue >> 8);
    CLOCK_RCAP2L = (uint8_t)reloadValue;
    CLOCK_TH2 = (uint8_t)(reloadValue >> 8);
    CLOCK_TL2 = (uint8_t)reloadValue;
    CLOCK_TF2 = 0;

    minutes = 0;
    seconds = 0;
    tenths = 0;
    hundreths = 0;
    clockRunning = 1;
    displayPending = 1;
    ledToggleTicks = 0;

    CLOCK_ET2 = 1;
    EA = 1;
    CLOCK_TR2 = 1;

    P1_4 = 0;
}

/**
 * Clock_Start
 * @brief Resumes counting from the current time.
 */
void Clock_Start(void)
{
    __critical
    {
        clockRunning = 1;
    }
}

/**
 * Clock_Stop
 * @brief Stops counting without resetting elapsed time.
 */
void Clock_Stop(void)
{
    __critical
    {
        clockRunning = 0;
    }
}

/**
 * Clock_Reset
 * @brief Resets time and the partial timer interval to zero.
 */
void Clock_Reset(void)
{
    __critical
    {
        CLOCK_TR2 = 0;
        CLOCK_TF2 = 0;
        CLOCK_TH2 = (uint8_t)(CLOCK_TIMER2_RELOAD >> 8);
        CLOCK_TL2 = (uint8_t)CLOCK_TIMER2_RELOAD;
        minutes = 0;
        seconds = 0;
        tenths = 0;
        hundreths = 0;
        displayPending = 1;
        CLOCK_TR2 = 1;
    }
}

/**
 * Clock_GetTime
 * @brief Copies the current elapsed time atomically.
 */
void Clock_GetTime(uint8_t *currentMinutes,
                   uint8_t *currentSeconds,
                   uint8_t *currentTenths)
{
    if ((currentMinutes == 0) || (currentSeconds == 0) || (currentTenths == 0))
    {
        return;
    }

    __critical
    {
        *currentMinutes = minutes;
        *currentSeconds = seconds;
        *currentTenths = tenths;
    }
}

/**
 * Clock_UpdateDisplay
 * @brief Formats and displays the elapsed time in MM:SS.S format.
 */
static void Clock_UpdateDisplay(void)
{
    uint8_t savedRow;
    uint8_t savedColumn;
    char display[8];

    // Save current LCD cursor position
    Lcd_GetCursorPosition(&savedRow, &savedColumn);

    // Format minutes
    display[0] = '0' + (minutes / 10);
    display[1] = '0' + (minutes % 10);

    display[2] = ':';

    // Format seconds
    display[3] = '0' + (seconds / 10);
    display[4] = '0' + (seconds % 10);

    display[5] = '.';

    // Format tenths
    display[6] = '0' + tenths;
    display[7] = '\0';

    // Move to bottom-right corner
    Lcd_GotoXY(3, 9);
    Lcd_PutString(display);

    // Restore previous cursor position
    Lcd_GotoXY(savedRow, savedColumn);
}

/**
 * Timer2_ISR
 * @brief Updates elapsed time every 10 ms without calling other functions.
 */
void Timer2_ISR(void) __interrupt (5)
{
    __critical
    {
        CLOCK_TF2 = 0;

        if (clockRunning != 0)
        {
            hundreths++;
            if (hundreths >= CLOCK_TENTHS_PER_SECOND)
            {
                __asm
                    cpl _P1_4
                __endasm;

                hundreths = 0;
                Clock_UpdateDisplay();
                tenths++;
                if (tenths >= CLOCK_TENTHS_PER_SECOND)
                {
                    tenths = 0;
                    seconds++;
                    if (seconds >= 60)
                    {
                        seconds = 0;
                        minutes++;
                        if (minutes >= 100)
                        {
                            minutes = 0;
                        }
                    }
                }
                displayPending = 1;
            }
        }
    }
}

/**
 * Clock_Menu
 * @brief Runs the serial terminal controls for the elapsed clock.
 */
void Clock_Menu(void)
{
    char command;
    uint8_t currentMinutes;
    uint8_t currentSeconds;
    uint8_t currentTenths;

    printf_tiny("\r\n----------------------------------------------------------\r\n");
    printf_tiny("|                    ELAPSED CLOCK                      |\r\n");
    printf_tiny("----------------------------------------------------------\r\n");

    while (1)
    {
        printf_tiny("[S] Start  [P] Stop  [R] Reset  [T] Time  [Q] Quit\r\n>>> ");
        command = GetCommandChar();

        if (command == '\0')
        {
            continue;
        }

        switch (command)
        {
            case 's':
            case 'S':
                Clock_Start();
                printf_tiny("Clock started.\r\n");
                break;
            case 'p':
            case 'P':
                Clock_Stop();
                printf_tiny("Clock stopped.\r\n");
                break;
            case 'r':
            case 'R':
                Clock_Reset();
                printf_tiny("Clock reset.\r\n");
                break;
            case 't':
            case 'T':
                Clock_GetTime(&currentMinutes, &currentSeconds, &currentTenths);
                printf_tiny("Elapsed time: %02u:%02u.%u\r\n",
                       (unsigned int)currentMinutes,
                       (unsigned int)currentSeconds,
                       (unsigned int)currentTenths);
                break;
            case 'q':
            case 'Q':
                printf_tiny("Returning to the main menu.\r\n");
                return;
            default:
                printf_tiny("Invalid option. Choose S, P, R, T, or Q.\r\n");
                break;
        }
    }
}
