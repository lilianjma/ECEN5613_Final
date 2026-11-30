/*******************************************************************************
File Name: final_common.h
Description: Defines shared lab constants, buffer metadata, global state, and
             declarations for the allocation and storage-interface modules.
Author: Lilian Ma
Tools:
Compiler: SDCC
Linker: SDCC (SDLD)
Debugger: Not used
HEX conversion: packihx
*******************************************************************************/

#ifndef FINAL_COMMON_H
#define FINAL_COMMON_H

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <mcs51/8051.h>

////////////////////////////////////////////////////////////////////////////////
//                                 Macros                                     //
////////////////////////////////////////////////////////////////////////////////

extern volatile uint8_t debugPrintToggle;

// Debugging macro: if DEBUG=1, then print statement will be in binaries
#if DEBUG
#define DEBUG_PRINT(...)    do { if (debugPrintToggle != 0u) { printf_tiny("%s:%u     ", __FILE__, (unsigned int)__LINE__); printf_tiny(__VA_ARGS__); } } while (0)
#else
#define DEBUG_PRINT(...)    ((void)0)
#endif

// Debugging macro: enable the debug latch
#if DEBUGPORT_ENABLE
extern volatile uint8_t __xdata __at (0xFFFF) DebugPort;
#define DEBUGPORT(value)    (DebugPort = (uint8_t)(value))
#else
#define DEBUGPORT(value)    ((void)0)
#endif

// Sizes and counts
#define MAX_UINT16              65535 // Maximum value of a 16-bit unsigned integer.
#define HEAP_SIZE               8192
#define MIN_BUFFER_SIZE         64
#define MAX_BUFFER_SIZE         1024
#define USER_BUFFER_COUNT       6
#define MAX_BUFFER_COUNT        44

#define END_PROGRAM while (1)

////////////////////////////////////////////////////////////////////////////////
//                                 Operations                                 //
////////////////////////////////////////////////////////////////////////////////
#define SET_BIT(value, bit)              ((1 << (bit)) | (value))
#define CLEAR_BIT(value, bit)            (~(1 << (bit)) & (value))
#define SHIFT_BIT(bit)                     (1 << (bit))

////////////////////////////////////////////////////////////////////////////////
//                                Structs                                     //
////////////////////////////////////////////////////////////////////////////////
typedef struct
{
    uint8_t bufferNumber;
    uint16_t allocatedSize;
    uint16_t storedCharacterCount;
} BufferData_t;

////////////////////////////////////////////////////////////////////////////////
//                             Global Variables                               //
////////////////////////////////////////////////////////////////////////////////

extern uint8_t __xdata *heap;
extern uint8_t __xdata *buffers[MAX_BUFFER_COUNT];
extern BufferData_t bufferData[USER_BUFFER_COUNT];

////////////////////////////////////////////////////////////////////////////////
//                                Functions                                   //
////////////////////////////////////////////////////////////////////////////////

void DelayMs(uint16_t milliseconds);

void delay(void);

/**
 * ToggleDebugPrint
 * @brief Enables or disables runtime debug output.
 * @return The new debug-output state: nonzero when enabled, zero when disabled.
 */
uint8_t ToggleDebugPrint(void);

/**
 * GetCommandChar
 * @brief Reads a line and accepts it only when it contains one command character.
 * @return The command character, or '\0' for empty or multi-character input.
 */
char GetCommandChar(void);

/**
 * Timer0_DelayTicks
 * @brief Blocks until Timer0 has counted the specified number of ticks.
 * @param ticks Number of timer increments to wait. Zero is treated as 65536 ticks.
 */
void Timer0_DelayTicks(uint16_t ticks);

/**
 * UpdateBufferData
 * @brief Helper for the bufferData global variable; sets a buffer's index and
 *        allocated size and clears its stored character count.
 * @param bufferIndex Index of the buffer to update.
 * @param bufferAllocatedSize Allocated buffer size in bytes.
 */
void UpdateBufferData(uint8_t bufferIndex, uint16_t bufferAllocatedSize);

/**
 * GetBufferStartAddress
 * @brief BufferData helper that gets the starting address of an allocated buffer.
 * @param bufferIndex Index of the buffer.
 * @return The buffer's starting address as a 16-bit value.
 */
uint16_t GetBufferStartAddress(uint8_t bufferIndex);

/**
 * GetBufferEndAddress
 * @brief BufferData helper that gets the address of the final byte in an
 *        allocated buffer.
 * @param bufferIndex Index of the buffer.
 * @return The buffer's final-byte address as a 16-bit value.
 */
uint16_t GetBufferEndAddress(uint8_t bufferIndex);

/**
 * ParseDecimalValue
 * @brief Other helper that reads serial input through a line ending and parses
 *        decimal digits, limiting values above MAX_BUFFER_SIZE to MAX_BUFFER_SIZE + 1.
 * @return The parsed value, or MAX_BUFFER_SIZE + 1 when it exceeds the limit.
 */
uint16_t ParseDecimalValue(void);

#endif