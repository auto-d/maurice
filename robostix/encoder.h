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
#if !defined (ENCODER_H_INCLUDED)
#define ENCODER_H_INCLUDED

/**
 * @defgroup Encoders
 * @ingroup Robostix
 */

#include "motor.h"

/**
 * @addtogroup Encoders
 * @{
 */

/** ****************************************************************************
 * Initialize the encoder API
 */
void encoderInit(void);
/** ****************************************************************************
 * Set position information for one or more motors
 *
 * @param motor the motor(s) to address
 * @param the new count to store
 */
void encoderSetPos(MOTOR_ID motor, int32_t count);
/** ****************************************************************************
 * Retrieve position information for a motor
 *
 * @param motor the motor to address
 *
 * @return the encoder count
 */
int32_t encoderGetPos(MOTOR_ID motor);

/** @} */

#endif
