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
#if !defined(MOTOR_H_INCLUDED)
#define MOTOR_H_INCLUDED

/**
 * @defgroup Motors
 * @ingroup Robostix
 */

#include <inttypes.h>

/**
 * @addtogroup Motors
 * @{
 */

/**
 * Bitmask to identify motors
 */
typedef enum
{
    FRONT_LEFT    = 0x01,
    FRONT_RIGHT   = 0x02,
    REAR_LEFT     = 0x04,
    REAR_RIGHT    = 0x08,
    MOTOR_INVALID = 0x10
} MOTOR_ID;

#define LEFT  (FRONT_LEFT | REAR_LEFT)
#define RIGHT (FRONT_RIGHT | REAR_RIGHT)

/** ****************************************************************************
 * Set the speed on a given motor bank
 *
 * @param speed  speed to associate with motor:
 *                0 : neutral 
 *                + : forward
 *                - : reverse
 * @param motor  bitmask indicating the target motors (LEFT, RIGHT, or LEFT & RIGHT) 
 */
void motorSetSpeed(int8_t speed, uint8_t motor);
/** ****************************************************************************

 * Initialize the motor API
 */
void motorInit(void);

/** @} */

#endif
