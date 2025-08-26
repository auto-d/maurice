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
#include <stdio.h>
#include "Hardware.h"
#include "UART.h"
#include "serial.h"
#include "Crc8.h"
#include "Log.h"
#include "../gumstix/common.h"

/**
 * @addtogroup Serial
 * @{
 */

/******************************************************************************/
void serialInit(void)
{
    // The first handle opened for read goes to stdin, and the first handle
    // opened for write goes to stdout.

#if defined( __AVR_LIBC_VERSION__ )
    fdevopen( UART0_PutCharStdio, UART0_GetCharStdio );
#else
    fdevopen( UART0_PutCharStdio, UART0_GetCharStdio, 0 );
#endif

    LOGBUF0("Serial API initialized.\n"); 
}
/******************************************************************************/
uint16_t checksumCompute(MSG* msg)
{
    /**@todo implement a better checksum lol ... common/Crc8.h */
    uint16_t chk; 
    uint16_t i;

    chk = msg->header.size; 
    chk += msg->header.type; 

    for (i = 0; i < msg->header.size; i++)
    {
        chk += msg->data[i]; 
    }

    return chk; 
}
/******************************************************************************/
RESULT serialReceiveMessage(MSG* msg)
{
    static RESULT result = ERROR; 
    static uint16_t size = 0;     
    static uint16_t checksum; 

    size = fread((void*)&checksum, sizeof(checksum), 1, stdin);
    if (sizeof(checksum) == size)
    {        
        size = fread((void*)&msg->header, sizeof(MSG_HEADER), 1, stdin);
        if (sizeof(MSG_HEADER) == size)
        {
            size = fread((void*)&msg->data, msg->header.size, 1, stdin); 
            if (size == msg->header.size) 
            {
                if (checksum == checksumCompute(msg))
                {            
                    result = OK; 
                }
                else { result = DATA_CORRUPT; } 
            }
        }
    }
    
    return result; 
}
/******************************************************************************/
RESULT serialSendMessage(MSG* msg)
{
    static RESULT result = ERROR; 
    static uint16_t size = 0;     
    static uint16_t checksum; 

    checksum = checksumCompute(msg); 
    
    size = fwrite((void*)&checksum, sizeof(checksum), 1, stdout); 
    if (size == sizeof(checksum))
    {
        size = fwrite((void*)&msg, sizeof(MSG_HEADER) + msg->header.size, 1, stdout);
        if (size == sizeof(MSG_HEADER) + msg->header.size)
        {
            result = OK; 
        }
    }

    return result; 
}

/** @} */
