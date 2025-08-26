/**
 * @file
 * 
 * Defines the khepera remote control task
 *
 * @defgroup Shell
 * @ingroup  Maurice
 */
#ifndef _REMOTE_H_
#define _REMOTE_H_

#include "common.h"

/**
 * Starts the remote control task
 *
 * @return Whether or not the task was started successfully
 */
RESULT startShell(); 
/**
 * Stop it
 */
void stopShell();

#endif


