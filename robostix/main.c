/*****************************************************************************
 *
 *   This program is free software; you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation; either version 2 of the License, or
 *   (at your option) any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *   GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *   along with this program; if not, write to the Free Software
 *   Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 *
 *****************************************************************************/
/**
 * @file
 * 
 * @brief Robostix entry
 * @ingroup Maurice
 * @defgroup Robostix
 */

#include <stdio.h>
#include <avr/io.h>
#if defined( __AVR_LIBC_VERSION__ )
#   include <avr/interrupt.h>
#else
#   include <avr/signal.h>
#endif
#include <compat/twi.h>
#include <stdio.h>
#include <inttypes.h>
#include "Hardware.h"
#include "i2c-io.h"
#include "i2c-slave-boot.h"
#include "Log.h"
#include "Delay.h"
#include "Timer.h"
#include "UART.h"
#include "serial.h"
#include "motor.h"
#include "encoder.h"
#include "../gumstix/common.h"
#include "svn-version.h"
#include "rawio.h"

/******************************************************************************* 
 * Define a bunch of commands we want to support...
 *******************************************************************************/
#include "rs_commands.h"

/**
 * @addtogroup Robostix
 * @{ 
 */

/******************************************************************************* 
 * Now a common means for dispatching the commands...
 *******************************************************************************/

/** 
 * Generic message handler function prototype
 *
 * @param in  address of the location to read input data from
 * @param out address of the location to write output data to
 * @note  due to some unforeseen stuffs, the in / out locations overlap
 *        so complete your read (from *in) before you write (to *out) 
 *
 * @param size number of bytes in *in, initially.  number of bytes written
 *        to *out upon return
 *
 * @return status code
 */
typedef RESULT (*msgHandler)(uint8_t* in, uint8_t* out, uint8_t* size); 
#define MSG_HANDLER(name) RESULT name(uint8_t* in, uint8_t* out, uint8_t* size)

/** Default to off */
int g_log = 0; 

/******************************************************************************* 
 * And implement a handler per command type..  .
 *******************************************************************************/

/******************************************************************************/
MSG_HANDLER(asyncPollHandler)
{
    return NOT_IMPL; 
}
/******************************************************************************/
MSG_HANDLER(getInfoHandler)
{
    I2C_IO_Info_t *info = (I2C_IO_Info_t *)out;

    LOGBUF0( "GetInfo\n" );

    info->version       = I2C_IO_API_VERSION;
    info->minVersion    = I2C_IO_API_MIN_VERSION;
    info->svnRevision   = SVN_REVISION;

    *size = sizeof( *info );

    return OK;
} 
/******************************************************************************/
MSG_HANDLER(getGPIOHandler)
{
    I2C_IO_Get_GPIO_t *req = (I2C_IO_Get_GPIO_t *)in; 
    uint8_t         portNum = req->portNum;

    if ( portNum > NUM_PORTS )
    {
        portNum = 0;
    }

    *size = 1; 
    *out = *(gPIN[ portNum ]);

    LOGBUF2("GetGPIO Port %c: 0x%02x\n", portNum + 'A', *out);

    return OK;
} 
/******************************************************************************/
MSG_HANDLER(setGPIOHandler)
{
    I2C_IO_Set_GPIO_t *req = (I2C_IO_Set_GPIO_t *)in; 
    uint8_t     portNum = req->portNum;
    uint8_t     pinMask = req->pinMask;
    uint8_t     pinVal  = req->pinVal;

    if ( portNum > NUM_PORTS )
    {
        portNum = 0;
    }

    LOGBUF3( "SetGPIO Port %c: Mask:0x%02x Val:0x%02x\n", portNum + 'A', pinMask, pinVal );

    *(gPORT[ portNum ]) &= ~pinMask;
    *(gPORT[ portNum ]) |= ( pinVal & pinMask );

    *size = 0; 

    return OK;
}
/******************************************************************************/
MSG_HANDLER(getGPIODirHandler)
{
    I2C_IO_Get_GPIO_t *req = (I2C_IO_Get_GPIO_t *)in; 
    uint8_t portNum = req->portNum;

    if ( portNum > NUM_PORTS )
    {
        portNum = 0;
    }

    *size = 1; 
    *out = *(gDDR[ portNum ]);

    LOGBUF2( "GetGPIODir Port %c: 0x%02x\n", portNum + 'A', *out);

    return OK;
} 
/******************************************************************************/
MSG_HANDLER(setGPIODirHandler)
{
    I2C_IO_Set_GPIO_t *req = (I2C_IO_Set_GPIO_t *)in; 
    uint8_t     portNum = req->portNum;
    uint8_t     pinMask = req->pinMask;
    uint8_t     pinVal  = req->pinVal;

    if ( portNum > NUM_PORTS )
    {
        portNum = 0;
    }

    LOGBUF3( "SetGPIODir Port %c: Mask:0x%02x Val:0x%02x\n", portNum + 'A', pinMask, pinVal );

    *(gDDR[ portNum ]) &= ~pinMask;
    *(gDDR[ portNum ]) |= ( pinVal & pinMask );

    *size = 0; 

    return OK;
} 
/******************************************************************************/
MSG_HANDLER(getADCHandler)
{
    I2C_IO_Get_ADC_t    *req = (I2C_IO_Get_ADC_t *)in; 
    uint8_t              mux = req->mux;

    // Set ADMUX but don't mess with REFS0 & REFS1
    ADMUX = ( ADMUX & (( 1 << REFS1 ) | ( 1 << REFS0 ))) | mux;

    // Start the conversion
    ADCSR = ADCSR | ( 1 << ADSC );

    // Wait for it to complete
    while ( ADCSR & ( 1 << ADSC ));

    *size = 2; 
    out[ 0 ] = ADCL;
    out[ 1 ] = ADCH;

    LOGBUF3( "GetADC mux:%d read 0x%02x%02x\n", mux, out[ 1 ], out[ 0 ]);

    return OK;
} 
/******************************************************************************/
MSG_HANDLER(readReg8Handler)
{
    I2C_IO_ReadReg8_t  *req = (I2C_IO_ReadReg8_t *)in; 
    volatile uint8_t   *regPtr = (volatile uint8_t *)(int)(req->reg);

    *size = 1; 
    *out = *regPtr;

    LOGBUF2( "ReadReg8 reg:0x%02x read 0x%02x\n", (uint8_t)(int)regPtr, out[ 0 ]);

    return OK;
} 
/******************************************************************************/
MSG_HANDLER(readReg16Handler)
{
    I2C_IO_ReadReg16_t *req = (I2C_IO_ReadReg16_t *)in; 
    volatile uint16_t  *regPtr = (volatile uint16_t *)(int)(req->reg);
    uint16_t            regVal = *regPtr; 

    *size = 1; 
    out[ 0 ] = (uint8_t)(  regVal        & 0xFF );
    out[ 1 ] = (uint8_t)(( regVal >> 8 ) & 0xFF );

    LOGBUF3( "ReadReg16 reg:0x%02x read 0x%02x%02x\n", (uint8_t)(int)regPtr, out[ 1 ], out[ 0 ]);

    return OK;
}
/******************************************************************************/
MSG_HANDLER(writeReg8Handler)
{
    I2C_IO_WriteReg8_t  *req = (I2C_IO_WriteReg8_t *)in; 
    volatile uint8_t   *regPtr = (volatile uint8_t *)(int)(req->reg);

    *regPtr = req->val;

    LOGBUF2( "WriteReg8 reg:0x%02x wrote 0x%02x\n", (uint8_t)(int)regPtr, req->val);

    *size = 0; 

    return OK;
} 
/******************************************************************************/
MSG_HANDLER(writeReg16Handler)
{
    I2C_IO_WriteReg16_t *req = (I2C_IO_WriteReg16_t *)in; 
    volatile uint8_t   *regPtr = (volatile uint8_t *)(int)(req->reg);
    uint8_t             valH = (( req->val >> 8 ) & 0xFF );
    uint8_t             valL = (  req->val        & 0xFF );

    // For writing 16 bit registers, we need to write the high byte first

    regPtr[ 1 ] = valH;
    regPtr[ 0 ] = valL;

    LOGBUF3( "WriteReg16 reg:0x%02x wrote 0x%02x%02x\n", (uint8_t)(int)regPtr, valH, valL );

    *size = 0; 

    return OK;
}
/******************************************************************************/
MSG_HANDLER(encoderGetPosHandler)
{
    EncoderGetPos_t* cmd = (EncoderGetPos_t*)in; 
    EncoderGetPosResponse_t* res = (EncoderGetPosResponse_t*)out;

    res->pos = encoderGetPos(cmd->id); 

    *size = sizeof(EncoderGetPosResponse_t); 

    return OK; 
}
/******************************************************************************/
MSG_HANDLER(encoderSetPosHandler)
{
    EncoderSetPos_t* cmd = (EncoderSetPos_t*)in;
    encoderSetPos(cmd->id, cmd->pos); 

    *size = 0; 

    return OK; 
}
/******************************************************************************/
MSG_HANDLER(motorSetSpeedHandler)
{
    MotorSetSpeed_t* cmd = (MotorSetSpeed_t*)in; 
    motorSetSpeed(cmd->speed, cmd->id); 

    *size = 0;

    return OK; 
}
/******************************************************************************/
MSG_HANDLER(debugSetLoggingHandler)
{
    g_log = *in; 
    LOGBUF1("Log bool set to %d\n", g_log); 

    return OK; 
}


/******************************************************************************* 
 * Then map the handlers to a command type...
 *******************************************************************************/

/**
 * Command to handler mapping
 * 
 * @note ensure the handlers are in sync with the RS_COMMAND enumeration!
 */
static const msgHandler HandlerMap[RS_COMMAND_COUNT] =
{
    asyncPollHandler,

    getInfoHandler, 
    getGPIOHandler, 
    setGPIOHandler,
    getGPIODirHandler, 
    setGPIODirHandler, 
    getADCHandler, 
    readReg8Handler, 
    readReg16Handler,
    writeReg8Handler, 
    writeReg16Handler,

    encoderGetPosHandler,
    encoderSetPosHandler,

    motorSetSpeedHandler, 

    debugSetLoggingHandler
};

/******************************************************************************* 
 * Finally glue the I2C interrupt handler to the handler map
 *******************************************************************************/

/** ****************************************************************************
 * I2C Interrupt service routine
 */
SIGNAL(SIG_2WIRE_SERIAL)
{
    if (!I2C_SlaveBootHandler())
    {
        LOGBUF1("Unrecognized status: 0x%x\n", TW_STATUS);
    }

    /*
     * Now that we've finished dealing with the interrupt, set the TWINT flag
     * which will stop the clock stretching and clear the interrupt source
     */
    TWCR |= (1 << TWINT);
}
/******************************************************************************/
void LogBytes(uint8_t *data, uint8_t size)
{
#if defined CFG_LOG_I2C_PACKETS
#if defined PERCENT_S_WORKS
    /* 
     * 32 bytes max, with two chars to represent each plus a space to separate, 
     * and then terminating null char
     */
    char buffer[32 * (2 + 1) + 1] = {0}; 
    uint8_t i;

    for (i = 0; i < size; i++)
    {
        sprintf(&buffer[i * 2], "%.2X ", data[i]);
    }
    LOGBUF3("  [%d byte(s) @ %#.4x: %s]\n", size, (uint8_t)(int)data, (int)buffer);
#else
    /*
     * Can't seem to get %s to work as a format character ... argle.  This is a
     * terrible way to log the data, as we'll fill up our queue of buffers in a 
     * hurry ... but it works for now.  Bumped buffers to 128 to support this 
     * (from 64). 
     */
    uint8_t i;

    LOGBUF2("  [%d byte(s) @ %#.4x: ", size, (uint8_t)(int)data);
    for (i = 0; i < size; i++)
    {
        LOGBUF1("%.2X ", data[i]);
    }
    LOGBUF0("]\n");

#endif 
#endif 
}
/** *************************************************************************
 * Called to process incoming i2c commands (defined in robostix/shared/i2c.h)
 *
 * @param packet the packet of data that was sent by the I2C master.  the 
 *        m_data field is also used for any response required
 * 
 * @return number of bytes in response to return to I2C master, 0 indicates
 *         no response will be sent (see i2c-slave.c implementation) 
 */
int dispatchCommand(I2C_Data_t *packet)
{
    RESULT result = ERROR;
    uint8_t size = 0; 

    LOGBUF0("=======================================================\n");
    LOGBUF1("Received I2C command (CRC=%#.2x):\n", packet->m_crc);
    LogBytes(packet->m_data, packet->m_len); 

    /*
     * From DH's i2c implementation: 
     *   Note: Under SMBus, a block write can consist of a command, a length,
     *         32 bytes of payload, and a CRC. 
     *
     *   A read response can consist of a length, 32 bytes of data, and a CRC.
     *
     * Let's take some guesswork out of the operation and force every command
     * AND response to provide the length.  Note that all dealings we'll have
     * with the i2c bus then are block transfers (differ only from normal 
     * transfer in that a size is supplied, so bytes in/out are variable). 
     * Luckily all DH's I/O funcs use block I/O, so we can preserve them easily
     * enough. 
     *
     * In some cases, such as DH's I2C I/O functions... a write block
     * is used (instead of process block) on the master (gumstix).  In these
     * cases it is assumed no data is returned, however you can return data
     * here which will force the i2c-slave.c code to try and put bits back on 
     * the wire.  I don't see how this case is handled, possibly it's no big 
     * deal... but I'm not interested in finding out at the moment.  Try to 
     * ensure the presence of a response here stays synchronized with the 
     * request code on the gumstix.  I.e. only return data for commands that 
     * are issued with I2CProcessBlock or I2CReadBlock. 
     *
     * Argh... this callback uses a single buffer for input and output ... but 
     * puts the length parameter in different spots (byte 1 for in, 2 for out). 
     * This is just the SMBus protocol getting exposed too far up...
     * I've already spent too much time on this, for now we'll 
     * pass the handler two pointers (one for input, one for output), with the 
     * understanding that the two buffers overlap.  So client must make a 
     * copy if it wants to work on these at the same time.
     * 
     * Oh, and we increment the size here as the slave code wants us to return 
     * the total bytes to deliver to the master.
     */
    if (packet->m_data[0] < RS_COMMAND_COUNT)
    {
        LOGBUF1("Dispatching command %d\n", packet->m_data[0]); 
        
        size = packet->m_data[1]; 

        result = HandlerMap[ packet->m_data[0] ](&packet->m_data[2], &packet->m_data[1], &size);
        if (size)
        {            
            packet->m_data[0] = size;
            size += 1; 
        }
    }
    else 
    {
        LOGBUF0("Unrecognized command, passing to bootloader...\n"); 
        if (I2C_SlaveBootProcessCommand(packet) >= 0 )
        {
            result = OK; 
        }
        else 
        {
            /**@todo figure out what to return if command is unknown to keep I2C happy */
            LOGBUF1("Unknown command: %d!\n", packet->m_data[0]); 
        }
    }

    LOGBUF1("Sending response (result = %d):\n", result);
    LogBytes(packet->m_data, size); 

    return size;
}
/** ****************************************************************************
 * Robostix vectors in here-ish and starts executing
 */
int main(void)
{
    /*
     * We're currently using I2C for command/control, so the serial messaging 
     * isn't needed.  The serial channel is now used exclusively for logging.  
     * Though note we still make use of the serialInit to prep the channel. 
     */
    InitHardware();    
    serialInit(); 
    LOGINIT(stdout);

    LOGBUF2("Maurice's Robostix client (I2C addr: 0x%02x; CRC %s)\n", 
            TWAR >> 1, (int)(CFG_I2C_USE_CRC ? "enabled" : "disabled"));

    motorInit(); 
    encoderInit();

    if (I2C_SlaveBootInit(dispatchCommand))
    {
        sei();
        LOGBUF0("Interrupts enabled\n");
    }
    else 
    {
        LOGBUF0("I2C slave boot initialization failed\n");        
        LED_ON(YELLOW);
    }

    /*
     * Just hang out and dump logs... if everything kicked off proper we'll be 
     * servicing i2c requests on the i2c-slave ISR's dime. 
     */
    while (1) 
    {
#if CFG_LOG_TO_BUFFER
        if (g_log)
        { 
            LogBufDump();
        }
#endif
    }

    return 0;
}

/** @} */
