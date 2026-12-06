/*******************************************************************************
File Name: serial.c
Description: Configures the UART and provides blocking serial character input
             and output functions.
Author: Lilian Ma
Tools:
Compiler: SDCC
Linker: SDCC (SDLD)
Debugger: Not used
HEX conversion: packihx
*******************************************************************************/

#include <mcs51/8051.h>
#include <stdint.h>

#define DEL_CHAR 0x7F
#define MAX_BUFFER_SIZE 200

char buffer[MAX_BUFFER_SIZE];

int putchar(int c);

/**
 * SerialInit
 * @brief Configures the UART and Timer1 for serial communication.
 */
void SerialInit(void)
{
    PCON &= 0x7F;
    SCON = 0x50;
    TMOD = (TMOD & 0x0F) | 0x20;
    TH1 = 0xFD;
    TL1 = 0xFD;
    TR1 = 1;
    TI = 1;
}

/**
 * getchar
 * @brief Receives and echoes one character from the serial port.
 * @return Received character.
 */
int getchar(void)
{
    uint8_t c;
    while (RI == 0);
    c = SBUF;
    RI = 0;
    if ((c >= 32) && (c <= 126))
    {
        putchar(c);
    }
    return c;
}

/**
 * putchar
 * @brief Transmits one character through the serial port.
 * @param c Character to transmit.
 * @return Transmitted character.
 */
int putchar(int c)
{
    if (c == '\n')
    {
        putchar('\r');
    }
    while (TI == 0);
    TI = 0;
    SBUF = (uint8_t)c;
    return c;
}

/**
 * GetLine
 * @brief Reads a newline-terminated line into the serial input buffer.
 * @return Pointer to the null-terminated line buffer.
 */
char * GetLine(void)
{
    uint16_t index = 0;
    int c;
    uint16_t maxLength = MAX_BUFFER_SIZE;

    while (1)
    {
        c = getchar();
        if ((c == '\r') || (c == '\n'))
        {
            buffer[index] = '\0';
            putchar('\n');

            break;
        }
        else if ((c == DEL_CHAR) || (c == '\b'))
        {
            if (index > 0)
            {
                putchar('\b');
                putchar(' ');
                putchar('\b');
                index--;
                buffer[index] = '\0';
            }
        }
        else if ((c >= 32) && (c <= 126))
        {
            if (index < maxLength - 1)
            {
                buffer[index++] = (char)c;
            }
        }
    }

    return buffer;
}

uint16_t GetStringLength(char * buf)
{
    uint16_t length = 0;

    while (buf[length] != '\0')
    {
        length++;
    }

    return length;
}

char CharToUpperCase(char c)
{
    if (c >= 'a' && c <= 'z')
    {
        c = c - ('a' - 'A');
    }

    return c;
}

void StringToUpperCase(char * str)
{
    while (*str != '\0')
    {
        *str = CharToUpperCase(*str);
        str++;
    }
}
