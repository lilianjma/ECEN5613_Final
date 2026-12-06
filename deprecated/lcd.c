/*******************************************************************************
File Name: lcd.c
Description: Provides a terminal for the lcd and supporting protocol/functionality.
Author: Lilian Ma
Tools: 
Compiler: SDCC
Linker: SDCC (SDLD)
Debugger: Not used
HEX conversion: packihx
LCD: Samsung SMC-1640A
*******************************************************************************/

#include "lcd.h"
#include "serial.h"

static const uint8_t rowAddressOffsets[] = {0x00, 0x40, 0x10, 0x50};
static uint8_t lcdCursorRow = 0;
static uint8_t lcdCursorColumn = 0;

#define LCD_ROW_COUNT       (4)
#define LCD_COLUMN_COUNT    (16)
#define LCD_CUSTOM_CHAR_COUNT (8)
#define LCD_CUSTOM_CHAR_ROWS  (8)
#define LCD_DDRAM_ROW_BYTES   (8)
#define LCD_DDRAM_HALF_SIZE   (40)
#define LCD_CGRAM_SIZE        (64)
#define LCD_DDRAM_ADDRESS_CMD (0x80)
#define LCD_CGRAM_ADDRESS_CMD (0x40)
#define LCD_PIXEL_MASK        (0x1F)

#define TIMER0_TICKS_PER_100US              (93)   // Timer0 ticks for at least 100 us at 11.0592 MHz in 12T mode. */
#define TIMER0_TICKS_PER_4_1MS              (3779) // Timer0 ticks for at least 4.1 ms at 11.0592 MHz in 12T mode. */
#define LCD_COMMAND_EXECUTION_DELAY_MS      (2)    // Delay between LCD commands when busy-flag polling is not used. */
#define LCD_INIT_POWER_ON_DELAY_MS          (15)   // Required wait after VCC rises to 4.5 V before initialization. */
#define LCD_INIT_WAKEUP_FUNCTION_SET        (0x30) // Initial 8-bit interface function-set write. */
#define LCD_FUNCTION_SET_8BIT_2LINE_5X8     (0x38) // Function Set (DL=1, N=1, F=0): 8-bit bus, 2-line display mode, 5x8-dot characters. */
#define LCD_DISPLAY_OFF                     (0x08) // Display off, cursor off, blink off. */
#define LCD_ENTRY_MODE_INCREMENT            (0x06) // Increment address after each data write; do not shift display. */
#define LCD_DISPLAY_CURSOR_ON               (0x0E) // Display on, cursor on, blink off. */

// ADDRESS DEFINITIONS
#define LCD_COMMAND_ADDRESS                 (0x8000) // Address range : 0x8000 - 0x83FF
#define LCD_ADDRESS_RW_BIT                  (1)      // A1 selects the LCD read/write operation
#define LCD_ADDRESS_RS_BIT                  (0)      // A0 selects the LCD instruction/data register

#define LCD_BF_ADDRESS              (LCD_COMMAND_ADDRESS | SHIFT_BIT(LCD_ADDRESS_RW_BIT)) // Address to read the busy flag (BF) from the LCD
#define LCD_WRITE_DATA_ADDRESS      (LCD_COMMAND_ADDRESS | SHIFT_BIT(LCD_ADDRESS_RS_BIT)) // Address to write to the LCD
#define LCD_READ_DATA_ADDRESS       (LCD_COMMAND_ADDRESS | SHIFT_BIT(LCD_ADDRESS_RW_BIT) | SHIFT_BIT(LCD_ADDRESS_RS_BIT)) // Address to read the address counter from the LCD

// USABLE ADDRESSES
#define __lcd_command_address ((volatile uint8_t __xdata *) 0x8000)
#define __lcd_bf_address ((volatile uint8_t __xdata *) 0x8001)
#define __lcd_write_data_address ((volatile uint8_t __xdata *) 0x8002)
#define __lcd_read_data_address ((volatile uint8_t __xdata *) 0x8003)

// MASKS
#define LCD_BF_MASK         (0x80) // Busy Flag = 1 when the LCD is busy processing a command

// FUNCTION
/**
 * DelayMs
 * @brief Delays for the specified number of milliseconds using Timer0.
 * @param milliseconds Number of milliseconds to delay.
 */
static void Lcd_ReadMemory(uint8_t addressCommand, uint8_t address, uint8_t *data, uint8_t count);
static void Lcd_DumpDdramRange(uint8_t startAddress);
static void Lcd_DumpCgram(void);
static uint8_t Lcd_ReadPatternRow(uint8_t rowIndex);
static void Lcd_PrintCharacterPreview(uint8_t ccode, const unsigned char rowValues[], uint8_t rowsEntered);
static void Lcd_CreateCustomCharacter(void);
static void Lcd_DisplayCustomCharacter(void);
static void Lcd_DisplayDog(void);

/**
 * LcdTerminal_Run
 * @brief Runs a terminal interface for the LCD.
 */
void LcdTerminal_Run(void)
{
    char command;
    uint16_t row;
    uint16_t column;

    // printf_tiny("\x1b[2J\x1b[H");
    printf_tiny("\r\n-------------------------------------------------------------\r\n");
    printf_tiny("|                     LCD CONTROL                           |\r\n");
    printf_tiny("-------------------------------------------------------------\r\n");

    while (1)
    {
        printf_tiny("\r\n  MENU\r\n");
        printf_tiny("  [W] Write text to the LCD\r\n");
        printf_tiny("  [S] Set the cursor (row 0-3, column 0-15)\r\n");
        printf_tiny("  [C] Clear the display\r\n");
        printf_tiny("  [H] Return the cursor home\r\n");
        printf_tiny("  [D] Dump LCD DDRAM and CGRAM\r\n");
        printf_tiny("  [M] Create and display a custom character\r\n");
        printf_tiny("  [V] Display a custom character\r\n");
        printf_tiny("  [B] Display the two-character bitmap logo\r\n");
        printf_tiny("  [Q] Return to the main menu\r\n");
        printf_tiny(">>> ");

        command = GetCommandChar();

        if (command == '\0')
        {
            continue;
        }

        switch (command)
        {
            case 'w':
            case 'W':
                printf_tiny("\r\n>>> ");
                Lcd_PutString(GetLine());
                printf_tiny("\r\n  Text sent to the LCD.\r\n");
                break;

            case 's':
            case 'S':
                printf_tiny("\r\n>>> Row (0-3): ");
                row = ParseDecimalValue();
                printf_tiny(">>> Column (0-15): ");
                column = ParseDecimalValue();
                if (row > 3 || column > 15)
                {
                    printf_tiny("\r\n  Invalid position. No cursor change made.\r\n");
                }
                else
                {
                    Lcd_GotoXY((uint8_t)row, (uint8_t)column);
                    printf_tiny("\r\n  Cursor moved to row %u, column %u.\r\n", (unsigned int)row, (unsigned int)column);
                }
                break;

            case 'c':
            case 'C':
                Lcd_Clear();
                printf_tiny("\r\n\r\n  LCD display cleared.\r\n");
                break;

            case 'h':
            case 'H':
                Lcd_ReturnHome();
                printf_tiny("\r\n\r\n  Cursor returned home.\r\n");
                break;

            case 'd':
            case 'D':
                Lcd_DumpRam();
                break;

            case 'm':
            case 'M':
                Lcd_CreateCustomCharacter();
                break;

            case 'v':
            case 'V':
                Lcd_DisplayCustomCharacter();
                break;

            case 'b':
            case 'B':
                Lcd_DisplayDog();
                break;

            case 'q':
            case 'Q':
            case 'e':
            case 'E':
                printf_tiny("\r\n\r\n  Returning to the main menu.\r\n");
                return;
            default:
                printf_tiny("\r\n\r\n  Unknown option. Choose W, P, C, H, D, M, V, L, B, or Q.\r\n");
                break;
        }

    }
}


////////////////////////////////////////////////////////////////////////////////
//                                 Helpers                                    //
////////////////////////////////////////////////////////////////////////////////

/**
 * Lcd_Command
 * @brief Sends an instruction to the LCD and waits for it to finish.
 * @param command LCD instruction byte.
 */
static void Lcd_Command(uint8_t command)
{
    *__lcd_command_address = command;
    Lcd_BusyWait(); // Wait until the LCD is ready
}

/**
 * Lcd_ReadMemory
 * @brief Reads consecutive bytes from LCD DDRAM or CGRAM.
 * @param addressCommand Command selecting DDRAM or CGRAM.
 * @param address Starting address in the selected RAM.
 * @param data Destination buffer for the bytes read.
 * @param count Number of bytes to read.
 */
static void Lcd_ReadMemory(uint8_t addressCommand,
                           uint8_t address,
                           uint8_t *data,
                           uint8_t count)
{
    uint8_t index;

    __critical
    {
        Lcd_Command((uint8_t)(addressCommand | address));

        for (index = 0; index < count; index++)
        {
            Lcd_BusyWait();
            data[index] = *__lcd_read_data_address;
        }
    }
}

/**
 * Lcd_DumpDdramRange
 * @brief Reads and prints one 40-byte DDRAM address range.
 * @param startAddress Starting DDRAM address of the range.
 */
static void Lcd_DumpDdramRange(uint8_t startAddress)
{
    uint8_t offset;
    uint8_t byteIndex;
    uint8_t data[LCD_DDRAM_ROW_BYTES];
    uint8_t address;

    for (offset = 0; offset < LCD_DDRAM_HALF_SIZE; offset += LCD_DDRAM_ROW_BYTES)
    {
        address = (uint8_t)(startAddress + offset);
        Lcd_ReadMemory(LCD_DDRAM_ADDRESS_CMD, address, data, LCD_DDRAM_ROW_BYTES);

        printf_tiny("%x:", (unsigned int)address);

        for (byteIndex = 0; byteIndex < LCD_DDRAM_ROW_BYTES; byteIndex++)
        {
            printf_tiny(" %x", (unsigned int)data[byteIndex]);
        }
        printf_tiny("\r\n");
    }
}

/**
 * Lcd_DumpCgram
 * @brief Reads and prints all 64 CGRAM bytes.
 */
static void Lcd_DumpCgram(void)
{
    uint8_t characterCode;
    uint8_t row;
    uint8_t address;
    uint8_t data[LCD_CUSTOM_CHAR_ROWS];

    printf_tiny("\nCGRAM (64 bytes; 8 custom 5x8 characters):\r\n");

    for (address = 0; address < LCD_CGRAM_SIZE; address += LCD_CUSTOM_CHAR_ROWS)
    {
        Lcd_ReadMemory(LCD_CGRAM_ADDRESS_CMD, address, data, LCD_CUSTOM_CHAR_ROWS);

        characterCode = (uint8_t)(address / LCD_CUSTOM_CHAR_ROWS);
    
        printf_tiny("Character %u, address %x:", (unsigned int)characterCode, (unsigned int)address);

        for (row = 0; row < LCD_CUSTOM_CHAR_ROWS; row++)
        {
            printf_tiny(" %x", (unsigned int)data[row]);
        }

        printf_tiny("\r\n");
    }
}

/**
 * Lcd_DumpRam
 * @brief Prints all DDRAM and CGRAM contents to the serial terminal.
 */
void Lcd_DumpRam(void)
{
    uint8_t savedRow;
    uint8_t savedColumn;

    Lcd_GetCursorPosition(&savedRow, &savedColumn);

    printf_tiny("\nDDRAM (80 bytes; addresses 00-27 and 40-67):\r\n");
    Lcd_DumpDdramRange(0x00);
    Lcd_DumpDdramRange(0x40);
    Lcd_DumpCgram();

    __critical
    {
        Lcd_GotoXY(savedRow, savedColumn);
    }
}

/**
 * Lcd_CreateChar
 * @brief Writes an eight-row 5x8 pattern into a CGRAM character slot.
 * @param ccode Character code in the range 0-7.
 * @param row_vals Pixel data for the eight rows; only the low five bits are used.
 */
void Lcd_CreateChar(unsigned char ccode, unsigned char row_vals[])
{
    uint8_t row;
    uint8_t savedRow;
    uint8_t savedColumn;

    if (ccode >= LCD_CUSTOM_CHAR_COUNT || row_vals == 0)
    {
        DEBUG_PRINT("Lcd_CreateChar: character code or row data is invalid.\r\n");
        return;
    }

    Lcd_GetCursorPosition(&savedRow, &savedColumn);

    __critical
    {
        Lcd_Command((uint8_t)(LCD_CGRAM_ADDRESS_CMD | (ccode * LCD_CUSTOM_CHAR_ROWS)));

        for (row = 0; row < LCD_CUSTOM_CHAR_ROWS; row++)
        {
            Lcd_BusyWait();
            *__lcd_write_data_address = (uint8_t)(row_vals[row] & LCD_PIXEL_MASK);
        }

        Lcd_BusyWait();

        Lcd_GotoXY(savedRow, savedColumn);
    }
}

/**
 * Lcd_ReadPatternRow
 * @brief Prompts for and parses one five-pixel character row.
 * @param rowIndex Zero-based row number used in the prompt.
 * @return Five-bit pixel pattern for the row.
 */
static uint8_t Lcd_ReadPatternRow(uint8_t rowIndex)
{
    char *input;
    uint8_t value;
    uint8_t column;

    while (1)
    {
        printf_tiny("Row %u, enter 5 bits (left to right, 1=on): ",
               (unsigned int)(rowIndex + 1));
        input = GetLine();
        value = 0;

        for (column = 0; column < 5; column++)
        {
            if (input[column] != '0' && input[column] != '1')
            {
                break;
            }
            value = (uint8_t)((value << 1) | (uint8_t)(input[column] - '0'));
        }

        if (column == 5 && input[5] == '\0')
        {
            return value;
        }

        printf_tiny("Invalid row. Enter exactly five 0 or 1 characters.\r\n");
    }
}

/**
 * Lcd_PrintCharacterPreview
 * @brief Prints the entered rows as a five-column pixel preview.
 * @param ccode Custom character code shown in the preview heading.
 * @param rowValues Pixel data for the eight character rows.
 * @param rowsEntered Number of rows entered so far.
 */
static void Lcd_PrintCharacterPreview(uint8_t ccode, const unsigned char rowValues[], uint8_t rowsEntered)
{
    uint8_t row;
    uint8_t column;

    printf_tiny("\nCharacter %u preview:\r\n", (unsigned int)ccode);
    printf_tiny("+-----+\r\n");
    for (row = 0; row < LCD_CUSTOM_CHAR_ROWS; row++)
    {
        printf_tiny("|");
        for (column = 0; column < 5; column++)
        {
            if (row < rowsEntered &&
                (rowValues[row] & (uint8_t)(1 << (4 - column))) != 0)
            {
                printf_tiny("#");
            }
            else
            {
                printf_tiny(".");
            }
        }
        printf_tiny("|\r\n");
    }
    printf_tiny("+-----+\r\n");
}

/**
 * Lcd_CreateCustomCharacter
 * @brief Reads a character pattern from the user and writes it to CGRAM.
 */
static void Lcd_CreateCustomCharacter(void)
{
    unsigned char rowValues[LCD_CUSTOM_CHAR_ROWS];
    uint16_t ccode;
    uint8_t row;

    printf_tiny("\nCustom character code (0-7): ");

    ccode = ParseDecimalValue();

    if (ccode >= LCD_CUSTOM_CHAR_COUNT)
    {
        printf_tiny("Invalid character code. No character was created.\r\n");
        return;
    }

    for (row = 0; row < LCD_CUSTOM_CHAR_ROWS; row++)
    {
        rowValues[row] = Lcd_ReadPatternRow(row);
        Lcd_PrintCharacterPreview((uint8_t)ccode, rowValues, (uint8_t)(row + 1));
    }

    Lcd_CreateChar((unsigned char)ccode, rowValues);

    __critical
    {
        Lcd_PutCharacter((char)ccode);
    }
}

/**
 * Lcd_DisplayCustomCharacter
 * @brief Prompts for a CGRAM code and writes that character to the LCD.
 */
static void Lcd_DisplayCustomCharacter(void)
{
    uint16_t ccode;

    printf_tiny("\nCustom character code to display (0-7): ");

    ccode = ParseDecimalValue();

    if (ccode >= LCD_CUSTOM_CHAR_COUNT)
    {
        printf_tiny("Invalid character code. Choose a value from 0 to 7.\r\n");
        return;
    }

    __critical
    {
        Lcd_PutCharacter((char)ccode);
    }
}

/**
 * Lcd_DisplayDog
 * @brief Loads and displays the two-character bitmap logo.
 */
static void Lcd_DisplayDog(void)
{
    unsigned char leftCharacter[LCD_CUSTOM_CHAR_ROWS]  = {0x00, 0x00, 0x00, 0x05, 0x0F, 0x1F, 0x07, 0x05};
    unsigned char rightCharacter[LCD_CUSTOM_CHAR_ROWS] = {0x00, 0x00, 0x00, 0x01, 0x02, 0x1C, 0x1C, 0x04};

    Lcd_CreateChar(0, leftCharacter);
    Lcd_CreateChar(1, rightCharacter);

    __critical
    {
        Lcd_PutCharacter(0);
        Lcd_PutCharacter(1);
    }

    printf_tiny("Two-character bitmap logo displayed at row 0, columns 7-8.\r\n");
}

////////////////////////////////////////////////////////////////////////////////
//                                Functions                                   //
////////////////////////////////////////////////////////////////////////////////

/**
 * Lcd_Init
 * @brief Initializes the LCD using the HD44780 initialization sequence.
 */
void Lcd_Init(void)
{
    DelayMs(16); // Wait for at least 15 ms after VCC rises to 4.5 V

    *__lcd_command_address = LCD_INIT_WAKEUP_FUNCTION_SET;
    DelayMs(5); // Wait for at least 4.1 ms

    *__lcd_command_address = LCD_INIT_WAKEUP_FUNCTION_SET;
    DelayMs(1); // Wait for at least 100 us

    *__lcd_command_address = LCD_INIT_WAKEUP_FUNCTION_SET;
    DelayMs(1); // Wait for at least 100 us

    Lcd_Command(LCD_FUNCTION_SET_8BIT_2LINE_5X8);
    Lcd_Command(LCD_DISPLAY_OFF);
    Lcd_Clear();

    Lcd_Command(LCD_ENTRY_MODE_INCREMENT);
    Lcd_Command(LCD_DISPLAY_CURSOR_ON);
}

/**
 * Lcd_BusyWait
 * @brief Waits until the LCD controller is ready to accept another command.
 */
void Lcd_BusyWait(void)
{
    __critical
    {
        while ((*__lcd_bf_address) & LCD_BF_MASK)
        {
        }
    }
    return;
}

/**
 * Lcd_GotoAddress
 * @brief Sets the cursor to the specified LCD DDRAM address.
 * @param addr LCD DDRAM address.
 */
void Lcd_GotoAddress(uint8_t addr)
{
    uint8_t data = 0;
    uint8_t ddramAddress = (uint8_t)(addr & 0x7F);

    data = SET_BIT(data, SET_DDRAM_ADDRESS) | addr; // Set bit 7 to 1 for DDRAM address

    Lcd_Command(data);

    lcdCursorColumn = (uint8_t)(ddramAddress & 0x0F);
    switch (ddramAddress & 0x70)
    {
        case 0x00:
            lcdCursorRow = 0;
            break;
        case 0x40:
            lcdCursorRow = 1;
            break;
        case 0x10:
            lcdCursorRow = 2;
            break;
        case 0x50:
            lcdCursorRow = 3;
            break;
        default:
            lcdCursorRow = LCD_ROW_COUNT;
            lcdCursorColumn = 0;
            break;
    }
}

/**
 * Lcd_GotoXY
 * @brief Sets the cursor to the specified row and column.
 * @param row Zero-based LCD row.
 * @param column Zero-based LCD column.
 */
void Lcd_GotoXY(uint8_t row, uint8_t column)
{
    uint8_t ddramAddress;

    if (row >= LCD_ROW_COUNT || column >= LCD_COLUMN_COUNT)
    {
        DEBUG_PRINT("Lcd_GotoXY: row %u or column %u is outside the 16x4 LCD.\r\n",
                    (unsigned int)row, (unsigned int)column);
        return;
    }

    ddramAddress = rowAddressOffsets[row] + column;

    Lcd_GotoAddress(ddramAddress);
}

/**
 * Lcd_GetCursorPosition
 * @brief Copies the tracked LCD cursor coordinates to the provided pointers.
 * @param row Receives the zero-based LCD row.
 * @param column Receives the zero-based LCD column.
 */
void Lcd_GetCursorPosition(uint8_t *row, uint8_t *column)
{
    __critical
    {
        if (row != 0 && column != 0)
        {
            *row = lcdCursorRow;
            *column = lcdCursorColumn;
        }
    }
}

/**
 * Lcd_PutCharacter
 * @brief Writes a character at the current LCD cursor position.
 * @param character Character to write.
 */
void Lcd_PutCharacter(char character)
{
    uint8_t data = (uint8_t)character;

    *__lcd_write_data_address = data;

    Lcd_BusyWait(); // Wait for character to be written

    __critical
    {
        lcdCursorColumn++;
        if (lcdCursorColumn >= LCD_COLUMN_COUNT)
        {
            lcdCursorColumn = 0;
            lcdCursorRow++;
            if (lcdCursorRow >= LCD_ROW_COUNT)
            {
                lcdCursorRow = 0;
            }
            Lcd_GotoXY(lcdCursorRow, lcdCursorColumn);
        }
    }
}

/**
 * Lcd_PutString
 * @brief Writes a null-terminated string starting at the current cursor position.
 * @param string Null-terminated string to write.
 */
void Lcd_PutString(char *string)
{
    while (*string != '\0')
    {
        Lcd_PutCharacter(*string);
        string++;
    }
}

/**
 * Lcd_Clear
 * @brief Clears the LCD display.
 */
void Lcd_Clear(void)
{
    Lcd_Command(SHIFT_BIT(CLEAR_DISPLAY));
    Lcd_BusyWait();
    lcdCursorRow = 0;
    lcdCursorColumn = 0;
    // DelayMs(LCD_COMMAND_EXECUTION_DELAY_MS);
}

/**
 * Lcd_ReturnHome
 * @brief Returns the cursor to the home position.
 */
void Lcd_ReturnHome(void)
{
    Lcd_Command(SHIFT_BIT(RETURN_HOME));
    Lcd_BusyWait();
    lcdCursorRow = 0;
    lcdCursorColumn = 0;
}