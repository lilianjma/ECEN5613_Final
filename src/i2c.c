/*******************************************************************************
File Name: i2c.c
Description: Protocol and its implementation for i2c.
Author: Lilian Ma
Tools:
Compiler: SDCC
Linker: SDCC (SDLD)
Debugger: Not used
HEX conversion: packihx
*******************************************************************************/

/*******************************************************************************
File Name: i2c.c
Description: Implements the I2C start, stop, byte transfer, ACK, EEPROM,
             and GPIO expander operations used by the laboratory application.
Author: Lilian Ma
Tools:
Compiler: SDCC
Linker: SDCC (SDLD)
Debugger: Not used
HEX conversion: packihx
*******************************************************************************/

#include <mcs51/8051.h>
#include "final_common.h"
#include "i2c.h"

#define I2C_SDA P1_2
#define I2C_SCL P1_3
#define I2C_BYTE_MSB_MASK (0x80)

static void I2c_SendAckBit(void);
static void I2c_SendNackBit(void);
static Status_t I2c_ReceivedAckBit(void);
static void I2c_SendStart(void);
static void I2c_SendStop(void);
static Status_t I2c_ReceiveByte(uint8_t *byte);
static Status_t I2c_SetInternalAddrCounter(uint8_t controlByte, uint8_t wordAddress);
static Status_t I2c_ReadFromCurrentAddr(uint8_t controlByte);

////////////////////////////////////////////////////////////////////////////////
//                                 Helpers                                    //
////////////////////////////////////////////////////////////////////////////////

/**
 * I2c_ClockHigh
 * @brief Releases the I2C clock line and waits for it to stabilize.
 */
static void I2c_ClockHigh(void)
{
    I2C_SCL = 1;
    delay();
#if DEBUG == 1
    if (I2C_SCL == 0u)
    {
        DEBUG_PRINT("I2c_ClockHigh: SCL remained low after being released.\r\n");
    }
#endif
}

/**
 * I2c_ClockLow
 * @brief Drives the I2C clock line low.
 */
static void I2c_ClockLow(void)
{
    I2C_SCL = 0;
    delay();
}

/**
 * I2c_ControlValue
 * @brief Adds the read/write direction bit to an I2C control byte.
 * @param controlByte Device control byte.
 * @param readBit I2C read or write direction bit.
 * @return Control byte with the direction bit applied.
 */
static uint8_t I2c_ControlValue(uint8_t controlByte, uint8_t readBit)
{
    return (uint8_t)((controlByte & 0xFEu) | (readBit & 1u));
}

/**
 * I2c_SendRawByte
 * @brief Transmits one I2C byte and verifies its ACK bit.
 * @param byte Byte to transmit.
 * @return SUCCESS if acknowledged; otherwise FAILURE.
 */
static Status_t I2c_SendRawByte(uint8_t byte)
{
    uint8_t bit;
    uint8_t sentByte = byte;
    Status_t status;

    for (bit = 0u; bit < 8u; bit++)
    {
        I2C_SDA = (byte & I2C_BYTE_MSB_MASK) ? 1 : 0;
        delay();
        I2c_ClockHigh();
        I2C_SCL = 0;
        delay();
        byte <<= 1;
    }

    status = I2c_ReceivedAckBit();
    if (status != SUCCESS)
    {
        DEBUG_PRINT("I2c_SendRawByte: byte 0x%x was NACKed.\r\n", (unsigned int)sentByte);
    }
    return status;
}

/**
 * I2c_WaitWriteCycle
 * @brief Waits for an EEPROM internal write cycle to complete.
 */
static void I2c_WaitWriteCycle(void)
{
    volatile uint16_t count;

    for (count = 0; count < 120; count++)
    {
        __asm
            nop
        __endasm;
    }
}

/**
 * I2c_SendAckBit
 * @brief Sends an ACK bit after receiving an I2C byte.
 */
static void I2c_SendAckBit(void)
{
    I2C_SDA = 0;
    delay();
    I2c_ClockHigh();
    I2C_SCL = 0;
    delay();
    I2C_SDA = 1;
}

/**
 * I2c_SendNackBit
 * @brief Sends a NACK bit after the final I2C read byte.
 */
static void I2c_SendNackBit(void)
{
    I2C_SDA = 1;
    delay();
    I2c_ClockHigh();
    I2C_SCL = 0;
    delay();
}

/**
 * I2c_ReceivedAckBit
 * @brief Receives and validates an ACK or NACK bit.
 * @return SUCCESS for ACK; otherwise FAILURE.
 */
static Status_t I2c_ReceivedAckBit(void)
{
    uint8_t acknowledged;

    I2C_SDA = 1;
    delay();
    I2c_ClockHigh();
    delay();
    delay();
    delay();

    acknowledged = (I2C_SDA == 0u);

    I2C_SCL = 0;

    delay();

    if (!acknowledged)
    {
        return FAILURE;
    }
    return SUCCESS;
}

/**
 * I2c_SendStart
 * @brief Generates an I2C start condition.
 */
static void I2c_SendStart(void)
{
    I2C_SDA = 1;
    I2c_ClockHigh();

    delay();
    I2C_SDA = 0;
    delay();
    I2C_SCL = 0;
    delay();
}

/**
 * I2c_SendStop
 * @brief Generates an I2C stop condition.
 */
static void I2c_SendStop(void)
{
    I2C_SDA = 0;
    delay();
    I2c_ClockHigh();

    I2C_SDA = 1;
    delay();
}

/**
 * I2c_ReceiveByte
 * @brief Receives one byte over I2C.
 * @param byte Receives the transferred byte.
 * @return SUCCESS if arguments are valid; otherwise INVALID_ARGUMENT.
 */
static Status_t I2c_ReceiveByte(uint8_t *byte)
{
    uint8_t bit;
    uint8_t value = 0u;

    if (byte == 0)
    {
        DEBUG_PRINT("I2c_ReceiveByte received a null output pointer.\r\n");
        return INVALID_ARGUMENT;
    }

    I2C_SDA = 1;

    delay();

    for (bit = 0u; bit < 8u; bit++)
    {
        value <<= 1;

        I2c_ClockHigh();

        if (I2C_SDA != 0u)
        {
            value |= 1u;
        }

        I2C_SCL = 0;

        delay();
    }

    *byte = value;

    return SUCCESS;
}

/**
 * I2c_SetInternalAddrCounter
 * @brief Sets the target device control byte and word address.
 * @param controlByte Device control byte.
 * @param wordAddress EEPROM or register address.
 * @return SUCCESS if the address is acknowledged; otherwise FAILURE.
 */
static Status_t I2c_SetInternalAddrCounter(uint8_t controlByte, uint8_t wordAddress)
{
    Status_t status;

    I2c_SendStart();

    status = I2c_SendRawByte(I2c_ControlValue(controlByte, I2C_WRITE_BIT));
    if (status != SUCCESS)
    {
        DEBUG_PRINT("I2c_SetInternalAddrCounter: control-byte NACK.\r\n");
        I2c_SendStop();
        return status;
    }

    status = I2c_SendRawByte(wordAddress);
    if (status != SUCCESS)
    {
        DEBUG_PRINT("I2c_SetInternalAddrCounter: word-address NACK.\r\n");
        I2c_SendStop();
        return status;
    }

    return SUCCESS;
}

/**
 * I2c_ReadFromCurrentAddr
 * @brief Starts a read from the device's current address counter.
 * @param controlByte Device control byte.
 * @return SUCCESS if the control byte is acknowledged; otherwise FAILURE.
 */
static Status_t I2c_ReadFromCurrentAddr(uint8_t controlByte)
{
    Status_t status;

    I2c_SendStart();

    status = I2c_SendRawByte(I2c_ControlValue(controlByte, I2C_READ_BIT));
    if (status != SUCCESS)
    {
        DEBUG_PRINT("I2c_ReadFromCurrentAddr: read-control NACK.\r\n");
        I2c_SendStop();
        return status;
    }

    return SUCCESS;
}

////////////////////////////////////////////////////////////////////////////////
//                                Functions                                   //
////////////////////////////////////////////////////////////////////////////////

/**
 * I2c_Init
 * @brief Initializes the I2C bus lines to their idle states.
 */
void I2c_Init(void)
{
    I2C_SDA = 1;
    I2c_ClockHigh();
}

/**
 * eereset
 * @brief Sends the EEPROM reset sequence on the I2C bus.
 */
void eereset(void)
{
    uint8_t pulse;

    I2c_SendStart();

    // Send 9 clock pulses to reset the EEPROM's internal state machine
    // I2c_SendStart() pulls it high first thus EEPROM_RESET_CLOCK_PULSES-1
    for (pulse = 0; pulse < EEPROM_RESET_CLOCK_PULSES - 1; pulse++)
    {
        I2c_ClockHigh();
        I2c_ClockLow();
    }

    I2c_SendStart();

    I2c_SendStop();
}

/**
 * I2c_GpioWriteByte
 * @brief Writes one byte to a GPIO expander.
 * @param controlByte GPIO expander control byte.
 * @param data Byte to write.
 * @return SUCCESS or an I2C failure status.
 */
Status_t I2c_GpioWriteByte(uint8_t controlByte, uint8_t data)
{
    Status_t status;
    controlByte = I2c_ControlValue(controlByte, I2C_WRITE_BIT);

    I2c_SendStart();

    status = I2c_SendRawByte(controlByte);

    if (status != SUCCESS)
    {
        I2c_SendStop();
        return status;
    }

    status = I2c_SendRawByte(data);
    if (status != SUCCESS)
    {
        I2c_SendStop();
        return status;
    }

    I2c_SendStop();

    return SUCCESS;
}

/**
 * I2c_GpioReadByte
 * @brief Reads one byte from a GPIO expander.
 * @param controlByte GPIO expander control byte.
 * @param data Receives the read byte.
 * @return SUCCESS or an I2C failure status.
 */
Status_t I2c_GpioReadByte(uint8_t controlByte, uint8_t *data)
{
    Status_t status;

    if (data == NULL)
    {
        return INVALID_ARGUMENT;
    }

    status = I2c_ReadFromCurrentAddr(controlByte);
    if (status != SUCCESS)
    {
        return status;
    }

    status = I2c_ReceiveByte(data);
    if (status != SUCCESS)
    {
        I2c_SendStop();
        return status;
    }

    I2c_SendNackBit();
    I2c_SendStop();

    return status;
}

/**
 * I2c_WriteByte
 * @brief Writes one byte to an EEPROM address.
 * @param controlByte EEPROM control byte.
 * @param wordAddress EEPROM word address.
 * @param data Byte to write.
 * @return SUCCESS or an I2C failure status.
 */
Status_t I2c_WriteByte(uint8_t controlByte, uint8_t wordAddress, uint8_t data)
{
    DEBUG_PRINT("I2c_WriteByte: control byte 0x%x, word address 0x%x, data 0x%x\r\n",
                (unsigned int)controlByte, (unsigned int)wordAddress, (unsigned int)data);
    Status_t status;

    status = I2c_SetInternalAddrCounter(controlByte, wordAddress);
    if (status != SUCCESS)
    {
        return status;
    }

    status = I2c_SendRawByte(data);
    if (status != SUCCESS)
    {
        DEBUG_PRINT("I2c_WriteByte: data-byte NACK.\r\n");
        I2c_SendStop();
        return status;
    }

    I2c_SendStop();

    I2c_WaitWriteCycle();
    return SUCCESS;
}

/**
 * I2c_ReadByte
 * @brief Reads one byte from an EEPROM address.
 * @param controlByte EEPROM control byte.
 * @param wordAddress EEPROM word address.
 * @param data Receives the read byte.
 * @return SUCCESS or an I2C failure status.
 */
Status_t I2c_ReadByte(uint8_t controlByte, uint8_t wordAddress, uint8_t *data)
{
    return I2c_ReadSequentialBytes(controlByte, wordAddress, data, 1u);
}

/**
 * I2c_ReadSequentialBytes
 * @brief Reads a sequence of bytes from an EEPROM address.
 * @param controlByte EEPROM control byte.
 * @param wordAddress Starting EEPROM word address.
 * @param data Destination buffer for read bytes.
 * @param length Number of bytes to read.
 * @return SUCCESS or an I2C failure status.
 */
Status_t I2c_ReadSequentialBytes(uint8_t controlByte, uint8_t wordAddress, uint8_t *data, uint16_t length)
{
    uint16_t index;
    Status_t status;

    if (length == 0u)
    {
        return SUCCESS;
    }

    if (data == 0)
    {
        DEBUG_PRINT("I2c_ReadSequentialBytes received invalid arguments.\r\n");
        return INVALID_ARGUMENT;
    }

    status = I2c_SetInternalAddrCounter(controlByte, wordAddress);
    if (status != SUCCESS)
    {
        return status;
    }

    status = I2c_ReadFromCurrentAddr(controlByte);
    if (status != SUCCESS)
    {
        return status;
    }

    // Read all but the last byte, sending an ACK after each byte
    for (index = 0; index < length - 1; index++)
    {
        status = I2c_ReceiveByte(&data[index]);
        if (status != SUCCESS)
        {
            DEBUG_PRINT("I2c_ReadSequentialBytes failed while receiving data.\r\n");
            I2c_SendStop();
            return status;
        }

        I2c_SendAckBit();
    }

    // Read the last byte and send a NACK to indicate the end of the read operation
    status = I2c_ReceiveByte(&data[length - 1]);
    if (status != SUCCESS)
    {
        DEBUG_PRINT("I2c_ReadSequentialBytes failed while receiving the final byte.\r\n");
        I2c_SendStop();
        return status;
    }

    I2c_SendNackBit();

    I2c_SendStop();
    return SUCCESS;
}
