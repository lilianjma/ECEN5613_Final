/*******************************************************************************
File Name: i2c.h
Description: Header file for i2c.c.
Author: Lilian Ma
Tools:
Compiler: SDCC
Linker: SDCC (SDLD)
Debugger: Not used
HEX conversion: packihx
*******************************************************************************/

#ifndef I2C_H
#define I2C_H

#include <stdint.h>

#define EEPROM_IC_ADDRESS           (0xA0u)
#define EEPROM_BLOCK_SIZE           (256u)
#define EEPROM_PAGE_SIZE            (16u)
#define EEPROM_SIZE_BYTES           (2048u)
#define EEPROM_RESET_CLOCK_PULSES   (9u)

#define GPIO_EXPANDER_ADDRESS_MIN   (0x70u)
#define GPIO_EXPANDER_ADDRESS_MAX   (0x77u)
#define GPIO_INT_n                  (P1_7)

#define I2C_CONTROL_BYTE_ICADDR_MASK    (0xF0u)

#define I2C_WRITE_CYCLE_POLLS       (100u)
#define I2C_CLOCK_STRETCH_POLLS     (1000u)
#define I2C_WRITE_BIT               (0u)
#define I2C_READ_BIT                (1u)

// Status Codes
typedef enum
{
    SUCCESS,
    FAILURE,
    TIMEOUT,
    INVALID_ARGUMENT,
    STATUS_LAST
} Status_t;

typedef struct
{
    uint8_t rwBit       : 1; // Bit[0]      Read/write bit
    uint8_t blockAddr   : 3; // Bit[3:1]    Block address
    uint8_t icAddr      : 4; // Bit[7:4]    Integrated circuit address, is 1010b for EEPROM
} ControlByte_t;

void I2c_Init(void);
void eereset(void);
Status_t I2c_WriteByte(uint8_t controlByte, uint8_t wordAddress, uint8_t data);
Status_t I2c_ReadByte(uint8_t controlByte, uint8_t wordAddress, uint8_t* data);
Status_t I2c_ReadSequentialBytes(uint8_t controlByte, uint8_t wordAddress, uint8_t* data, uint16_t length);
Status_t I2c_GpioWriteByte(uint8_t controlByte, uint8_t data);
Status_t I2c_GpioReadByte(uint8_t controlByte, uint8_t *data);

#endif