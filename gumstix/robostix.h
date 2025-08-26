/**
 * @file
 * 
 * @brief Gumstix interface to the Robostix.  
 *
 * Most of these functions could be abstracted some to hide that the 
 * implementation resides on the robostix.  But things start to get confusing in a hurry with
 * all the different implementations of encoderGetPos and whatnot between RS and GS source trees.
 * This makes things easier for my tired old brain. 
 * 
 * @defgroup RobostixComms
 * @ingroup Maurice
 */
#ifndef _ROBOSTIX_H_
#define _ROBOSTIX_H_

#include "common.h"
#include <termios.h>
#include "../robostix/motor.h"

/**
 * @addtogroup RobostixComms
 * @{
 */

/**
 * LED addressing
 */
typedef enum
{
    RED, 
    YELLOW, 
    BLUE
} LED_INDEX;


/**
 * Initialize the robostix API
 */
RESULT robostixInit(void);
/**
 * Issue a reset to the robostix 
 *
 * @param hard whether or not to perform a hard reset
 */
RESULT robostixReset(BOOL hard);
/**
 * Set a motor speed
 */
RESULT robostixMotorSetSpeed(MOTOR_ID id, int8_t speed);
/**
 * Get encoder value(s)
 *
 * @param id  motor bitmask
 * @param pos if multiple motors are requested this is the mean
 */
RESULT robostixEncoderGetPos(MOTOR_ID id, int32_t* pos);
/**
 * Set encoder value(s)
 */
RESULT robostixEncoderSetPos(MOTOR_ID id, int32_t pos);
/**
 * Get proximity sensor 
 */
RESULT robostixProxGet(BOOL* left, BOOL* right);
/**
 * Override LED state
 */
RESULT robostixLEDSet(LED_INDEX led, BOOL state); 
/**
 * Override LED state
 */
RESULT robostixLEDGet(LED_INDEX led, BOOL* state); 
/**
 * Set logging state
 */
RESULT robostixSetLogging(uint8_t enable);
/**
 * Connect stdin/stdout of the current process to the robostix serial channel... permits
 * interactive prodding and poking (if someone's listening on the other side).
 *
 * @param baud  baud rate for the connection
 * @param port  port to use, e.g. /dev/ttyS2
 * @return the result, fool!
 */
RESULT robostixShell(speed_t baudRate, const char* portStr);

/** @} */

#endif
