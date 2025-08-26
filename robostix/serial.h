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
#if !defined (SERIAL_H_INCLUDED)
#define SERIAL_H_INCLUDED

/**
 * @defgroup Serial
 * @ingroup Robostix
 */

#include "../gumstix/common.h"

/**
 * @addtogroup Serial
 * @{
 */

/** 
 * Message format
 */
typedef struct
{
    uint16_t size; 
    uint8_t  type;
} MSG_HEADER; 

#define MSG_DATA_MAX (512)

typedef struct
{
    MSG_HEADER header;    
    uint8_t    data[MSG_DATA_MAX]; 
} MSG; 

/** ****************************************************************************
 * Compute the checksum of a message
 */
uint16_t checksumCompute(MSG* msg);

/** ****************************************************************************
 * Initialize serial comms
 */
void serialInit(void);
/** ****************************************************************************
 * Receive a message over the serial channel
 */
RESULT serialReceiveMessage(MSG* msg);
/** ****************************************************************************
 * Send a message across the serial channel
 */
RESULT serialSendMessage(MSG* msg);

/** @} */

#endif
