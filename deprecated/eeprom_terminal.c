/*******************************************************************************
File Name: eeprom_terminal.c
Description: Provides a terminal interface for interacting with the EEPROM.
Author: Lilian Ma
Tools:
Compiler: SDCC
Linker: SDCC (SDLD)
Debugger: Not used
HEX conversion: packihx
EEPROM: 24LC16B
*******************************************************************************/

#include <stdint.h>
#include <stdio.h>
#include "lab4_common.h"
#include "i2c.h"
#include "serial.h"

#define EEPROM_ADDRESS_HEX_DIGITS  3u
#define EEPROM_BYTE_HEX_DIGITS     2u
#define EEPROM_DUMP_BYTES_PER_LINE  16u
#define HEX_INPUT_BUFFER_SIZE       6u
#define HEX_BASE                   16u
#define HEX_NIBBLE_BITS            4u
#define HEX_DECIMAL_DIGITS         10u

static int HexDigitValue(int character);
static Status_t ReadHexValue(char *buffer, uint16_t *value);
static Status_t EepromAddressOutOfRange(uint16_t address);
static Status_t HexDigitValueOutOfRange(uint16_t value);
static uint8_t ControlByteForAddress(uint16_t address);
static void PrintI2cError(Status_t status);
static void Eeprom_WriteByteCommand(void);
static void Eeprom_ReadByteCommand(void);
static void Eeprom_HexDumpCommand(void);

char* characterBuffer = NULL;

/**
 * EepromTerminal_Run
 * @brief Runs the serial terminal controls for the EEPROM.
 */
void EepromTerminal_Run(void)
{
    char command;

    // printf("\x1b[2J\x1b[H");
    printf("\n--------------------------------------------------------------\n");
    printf("|                   EEPROM & GPIO CONTROL                    |\n");
    printf("|             Device: 24LC16B | Size: 2 KB                  |\n");
    printf("--------------------------------------------------------------\n");

    while (1)
    {
        printf("[W]rite  [R]ead  [D]ump  [T] reset  [Q]uit\n>>> ");

        command = GetCommandChar();

        if (command == '\0')
        {
            continue;
        }

        switch (command)
        {
            case 'w':
            case 'W':
                Eeprom_WriteByteCommand();
                break;
            case 'r':
            case 'R':
                Eeprom_ReadByteCommand();
                break;
            case 'd':
            case 'D':
                Eeprom_HexDumpCommand();
                break;
            case 't':
            case 'T':
                eereset();
                printf("\nEEPROM reset sequence sent.\n");
                break;
            case 'q':
            case 'Q':
            case 'e':
            case 'E':
                printf("\nReturning to the main menu.\n");
                return;
            default:
                printf("\nInvalid option. Choose W, R, D, T, or Q.\n");
                break;
        }
    }
}

////////////////////////////////////////////////////////////////////////////////
//                                 Helpers                                    //
////////////////////////////////////////////////////////////////////////////////

/**
 * HexDigitValue
 * @brief Converts an ASCII hexadecimal digit to its numeric value.
 * @param character ASCII character to convert.
 * @return Numeric digit value, or -1 for an invalid character.
 */
static int HexDigitValue(int character)
{
    if (character >= '0' && character <= '9')
    {
        return character - '0';
    }
    if (character >= 'A' && character <= 'F')
    {
        return character - 'A' + HEX_DECIMAL_DIGITS;
    }
    if (character >= 'a' && character <= 'f')
    {
        return character - 'a' + HEX_DECIMAL_DIGITS;
    }

    printf("Invalid hex digit: %c\n", character);
    return -1;
}

/**
 * ReadHexValue
 * @brief Parses a hexadecimal string into a 16-bit value.
 * @param buffer Null-terminated hexadecimal input string.
 * @param value Receives the parsed value.
 * @return SUCCESS, or INVALID_ARGUMENT for malformed input.
 */
static Status_t ReadHexValue(char *buffer, uint16_t *value)
{
    uint16_t parsedValue = 0;
    uint8_t digitCount = 0;
    uint8_t invalid = 0;
    uint8_t maxDigits = 4; // Maximum digits for a 16-bit value
    uint8_t index;
    int character;
    int digit;

    if (value == 0)
    {
        DEBUG_PRINT("ReadHexValue received a null output pointer.\n");
        return INVALID_ARGUMENT;
    }

    // Skip leading whitespace and zeros
    for (index = 0; buffer[index] != '\0'; index++)
    {
        character = buffer[index];
        digit = HexDigitValue(character);
        
        if (digit < 0 || digitCount >= maxDigits)
        {
            invalid = 1;
        }
        else
        {
            parsedValue = (uint16_t)(parsedValue << 4 | (uint8_t)digit);
            digitCount++;
        }
    }

    if (invalid != 0 || digitCount == 0)
    {
        DEBUG_PRINT("ReadHexValue rejected malformed or empty input.\n");
        return INVALID_ARGUMENT;
    }

    *value = parsedValue;
    return SUCCESS;
}

/**
 * GetUserInputAddress
 * @brief Reads and validates an EEPROM address from the terminal.
 * @param address Receives the validated address.
 * @return SUCCESS if the address is valid; otherwise FAILURE.
 */
static Status_t GetUserInputAddress(uint16_t* address)
{
    characterBuffer = GetLine();

    if ((ReadHexValue(characterBuffer, address) != SUCCESS) || (EepromAddressOutOfRange(*address) != SUCCESS))
    {
        printf("Invalid EEPROM address.\n");
        return FAILURE;
    }
    return SUCCESS;
}

/**
 * ControlByteForAddress
 * @brief Builds the I2C control byte for an EEPROM address.
 * @param address EEPROM address.
 * @return I2C control byte containing the required device block address.
 */
static uint8_t ControlByteForAddress(uint16_t address)
{
    uint8_t controlByte = (uint8_t)((EEPROM_IC_ADDRESS & I2C_CONTROL_BYTE_ICADDR_MASK)
                        | ((address / EEPROM_BLOCK_SIZE) << 1) | I2C_WRITE_BIT);

    return controlByte;
}


/**
 * PrintI2cError
 * @brief Prints an EEPROM I2C operation status.
 * @param status I2C operation status.
 */
static void PrintI2cError(Status_t status)
{
    printf("EEPROM operation failed (status %u).\n", (unsigned int)status);
}

/**
 * EepromAddressOutOfRange
 * @brief Checks whether an EEPROM address is within the device range.
 * @param address Address to check.
 * @return SUCCESS if in range; otherwise INVALID_ARGUMENT.
 */
static Status_t EepromAddressOutOfRange(uint16_t address)
{
    if (address >= EEPROM_SIZE_BYTES)
    {
        DEBUG_PRINT("EepromAddressOutOfRange: address 0x%03X is out of range.\n", (unsigned int)address);
        return INVALID_ARGUMENT;
    }
    return SUCCESS;
}

/**
 * HexDigitValueOutOfRange
 * @brief Checks whether a parsed value fits in one byte.
 * @param value Value to check.
 * @return SUCCESS if the value fits; otherwise INVALID_ARGUMENT.
 */
static Status_t HexDigitValueOutOfRange(uint16_t value)
{
    if (value > 0xFFu)
    {
        DEBUG_PRINT("HexDigitValueOutOfRange: value 0x%X exceeds one byte.\n", (unsigned int)value);
        return INVALID_ARGUMENT;
    }

    return SUCCESS;
}

/**
 * Eeprom_WriteByteCommand
 * @brief Prompts for an address and data byte, then writes it to EEPROM.
 */
static void Eeprom_WriteByteCommand(void)
{
    uint16_t address;
    uint16_t value;
    Status_t status;

    printf("\n>>> Address (hex 000-7FF): ");
    if (GetUserInputAddress(&address) != SUCCESS)
    {
        return;
    }

    printf(">>> Data (hex 00-FF): ");
    characterBuffer = GetLine();
    if ((ReadHexValue(characterBuffer, &value) != SUCCESS) || (HexDigitValueOutOfRange(value) != SUCCESS))
    {
        return;
    }

    status = I2c_WriteByte(ControlByteForAddress(address), (uint8_t)address, (uint8_t)value);
    
    if (status != SUCCESS)
    {
        PrintI2cError(status);
        return;
    }

    printf("Wrote %03X: %02X\n", address, value);
}

/**
 * Eeprom_ReadByteCommand
 * @brief Prompts for an EEPROM address and reads its byte.
 */
static void Eeprom_ReadByteCommand(void)
{
    uint16_t address;
    uint8_t value;
    Status_t status;

    printf("\nAddress (hex 000-7FF):\n>>> ");

    if (GetUserInputAddress(&address) != SUCCESS)
    {
        return;
    }

    status = I2c_ReadByte(ControlByteForAddress(address), (uint8_t)address, &value);

    if (status != SUCCESS)
    {
        printf("EEPROM read failed (status %u).\n",
               (unsigned int)status);
        return;
    }

    printf("Read %03X: %02X\n", address, value);
}

/**
 * Eeprom_HexDumpCommand
 * @brief Prompts for and displays a hexadecimal EEPROM address range.
 */
static void Eeprom_HexDumpCommand(void)
{
    uint8_t data[EEPROM_SIZE_BYTES];
    uint16_t startAddress;
    uint16_t endAddress;
    // uint16_t address;
    // uint16_t blockRemaining;
    // uint16_t rangeRemaining;
    // uint16_t bytesToRead;
    // uint16_t index;
    Status_t status;

    printf("\n>>> Start address (hex 000-7FF): ");

    if (GetUserInputAddress(&startAddress) != SUCCESS)
    {
        return;
    }

    printf(">>> End address (hex 000-7FF): ");

    if (GetUserInputAddress(&endAddress) != SUCCESS)
    {
        return;
    }

    if (startAddress > endAddress)
    {
        printf("Start address must not exceed end address.\n");
        return;
    }

    // Read the specified range of bytes from the EEPROM
    uint8_t controlByte = ControlByteForAddress(startAddress);

    status = I2c_ReadSequentialBytes(controlByte, (uint8_t)startAddress, data, (uint16_t)(endAddress - startAddress + 1));

    if (status != SUCCESS)
    {
        DEBUG_PRINT("Eeprom_HexDumpCommand: I2c_ReadSequentialBytes failed with status %u.\n", (unsigned int)status);
        return;
    }

    printf("ADDRESS  DATA\n");
    for (uint16_t i = 0; i < (endAddress - startAddress + 1); i++)
    {
        if (i % EEPROM_DUMP_BYTES_PER_LINE == 0)
        {
            if (i != 0)
            {
                printf("\n");
            }
            printf("%03X:    ", (startAddress + i));
        }

        printf("%02X ", data[i]);
    }

    printf("\n");
}
