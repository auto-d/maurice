/**
 * @file
 *
 * Implements a wandering behavior
 */

#include "common.h"
#include "wanderer.h"
#include "motion.h"
#include "task.h"
#include "log.h"
#include "robostix.h"

/****************************** DATA ********************************************/
static char* szTaskName = "Crash Avoidance";

/****************************** FORWARD DECLARATIONS ****************************/
static void* crashAvoidance(void*);
/****************************** GLOBAL ******************************************/

/********************************************************************************/
RESULT startCrashAvoidance()
{
    RESULT res = ERROR; 

    res = robostixInit();
    if (!FAILED(res))
    {
        res = spawnTask(CRASH_AVOIDANCE, szTaskName, crashAvoidance);
    }
    else { LogError("Failed to start robostix\n"); }

    return res;
}
/********************************************************************************/
void stopCrashAvoidance()
{
    killTask(CRASH_AVOIDANCE); 
};

/****************************** LOCAL *******************************************/
/**
 * Main task...
 */
static void* crashAvoidance(void* foo)
{
    RESULT res = OK;
    BOOL left, right;
    unsigned timeout;
    BOOL ledState = FALSE; 

    timeout = 250; 
    while (SHUTDOWN != res)
    {
        res = taskWait(CRASH_AVOIDANCE, timeout);
        if (res == TIMEOUT) 
        {
            //LogVerbose("(%c)(%c)\n", left ? '*' : ' ', right ? '*' : ' '); 
            res = robostixProxGet(&left, &right);
            if (left && right)
            {
                motionLock(MOVE_FWD, TRUE); 
                motionLock(TURN_LEFT, FALSE); 
                motionLock(TURN_RIGHT, FALSE);
            }
            else if (left)
            {
                motionLock(MOVE_FWD, TRUE); 
                motionLock(TURN_LEFT, TRUE); 
                motionLock(TURN_RIGHT, FALSE); 
            }
            else if (right)
            {
                motionLock(MOVE_FWD, TRUE); 
                motionLock(TURN_LEFT, FALSE);                
                motionLock(TURN_RIGHT, TRUE);                
            }
            else 
            { 
                motionLock(MOVE_FWD, FALSE); 
                motionLock(TURN_LEFT, FALSE); 
                motionLock(TURN_RIGHT, FALSE); 
            }
        }
    }
}
