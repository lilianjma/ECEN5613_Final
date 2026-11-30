/*******************************************************************************
File Name: final_common.c
Description: Defines shared buffer state and helpers for buffer metadata,
             address lookup, and decimal input parsing.
Author: Lilian Ma
Tools:
Compiler: SDCC
Linker: SDCC (SDLD)
Debugger: Not used
HEX conversion: packihx
*******************************************************************************/

#include "final_common.h"
#include "serial.h"

#if DEBUGPORT_ENABLE
volatile uint8_t __xdata __at (0xFFFF) DebugPort;
#endif

#define TIMER0_TICKS_PER_MS                 (922)  // Timer0 ticks for approximately 1 ms at 11.0592 MHz in 12T mode. */

uint8_t __xdata *heap;
uint8_t __xdata *buffers[MAX_BUFFER_COUNT];
BufferData_t bufferData[USER_BUFFER_COUNT];
volatile uint8_t debugPrintToggle = 0u;

/**
 * DelayMs
 * @brief Delays for the specified number of milliseconds using Timer0.
 * @param milliseconds Number of milliseconds to delay.
 */
void DelayMs(uint16_t milliseconds)
{
    while (milliseconds > 0)
    {
        Timer0_DelayTicks(TIMER0_TICKS_PER_MS);
        milliseconds--;
    }
}

/**
 * delay
 * @brief Provides a short software delay for I2C signal timing.
 */
void delay(void)
{
    __asm
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
    __endasm;
}

/**
 * ToggleDebugPrint
 * @brief Toggles debug output and returns the new state.
 * @return One if debug output is enabled; zero otherwise.
 */
uint8_t ToggleDebugPrint(void)
{
    debugPrintToggle = (uint8_t)!debugPrintToggle;
    return debugPrintToggle;
}

/**
 * GetCommandChar
 * @brief Reads and validates a single-character command.
 * @return Valid command character, or '\0' if input is invalid.
 */
char GetCommandChar(void)
{
    char *commandLine = GetLine();

    if (commandLine[0] == '\0')
    {
        return '\0';
    }

    if (commandLine[1] != '\0')
    {
        printf_tiny("\r\nEnter a single command character.\r\n");
        return '\0';
    }

    return commandLine[0];
}

/**
 * Timer0_DelayTicks
 * @brief Blocks until the specified number of Timer0 ticks has elapsed.
 * @param ticks Number of Timer0 ticks to wait.
 */
void Timer0_DelayTicks(uint16_t ticks)
{
    uint16_t reloadValue = (uint16_t)(0u - ticks);

    TR0 = 0;
    TMOD = (TMOD & 0xF0u) | 0x01u;
    TH0 = (uint8_t)(reloadValue >> 8);
    TL0 = (uint8_t)reloadValue;
    TF0 = 0;
    TR0 = 1;
    while (TF0 == 0)
    {
    }
    TR0 = 0;
    TF0 = 0;
}

/**
 * UpdateBufferData
 * @brief Initializes metadata for an application buffer.
 * @param bufferIndex Index of the buffer.
 * @param bufferAllocatedSize Allocated size of the buffer.
 */
void UpdateBufferData(uint8_t bufferIndex, uint16_t bufferAllocatedSize)
{
    bufferData[bufferIndex].bufferNumber = bufferIndex;
    bufferData[bufferIndex].allocatedSize = bufferAllocatedSize;
    bufferData[bufferIndex].storedCharacterCount = 0;
}

/**
 * GetBufferStartAddress
 * @brief Gets the starting address of a buffer.
 * @param bufferIndex Index of the buffer.
 * @return Starting address of the buffer.
 */
uint16_t GetBufferStartAddress(uint8_t bufferIndex)
{
    return (uint16_t)(uintptr_t)buffers[bufferIndex];
}

/**
 * GetBufferEndAddress
 * @brief Gets the ending address of a buffer.
 * @param bufferIndex Index of the buffer.
 * @return Ending address of the buffer.
 */
uint16_t GetBufferEndAddress(uint8_t bufferIndex)
{
    return (uint16_t)(uintptr_t)(buffers[bufferIndex] + bufferData[bufferIndex].allocatedSize - 1);
}

/**
 * ParseDecimalValue
 * @brief Reads and parses a decimal integer from the serial terminal.
 * @return Parsed decimal value, bounded at MAX_BUFFER_SIZE + 1.
 */
uint16_t ParseDecimalValue(void)
{
    uint16_t value = 0;
    uint8_t digit;
    uint8_t c;

    while ((c = (uint8_t)getchar()) != '\r' && c != '\n')
    {
        if (c >= '0' && c <= '9')
        {
            digit = (uint8_t)(c - '0');
            if (value <= MAX_BUFFER_SIZE)
            {
                // Check if next value would exceed MAX_BUFFER_SIZE
                if (value > MAX_BUFFER_SIZE / 10 || (value == MAX_BUFFER_SIZE / 10 && digit > MAX_BUFFER_SIZE % 10))
                {
                    value = MAX_BUFFER_SIZE + 1;
                }
                else
                {
                    value = value * 10 + digit;
                }
            }
        }
    }

    putchar('\n');
    return value;
}
