/**
 * @file
 * 
 * Provides a heartbeat function
 */
#include "common.h"
#include "heartbeat.h"  /* definition */
#include "task.h"       /* spawnTask */
#include "unistd.h"     /* usleep */
#include "log.h"        /* TRACE */
#include <pthread.h>
#include "robostix.h"   

/**
 * @addtogroup Heartbeat 
 * @{ 
 */

/****************************** DATA ********************************************/
static char* szTaskName = "Heartbeat";

/****************************** FORWARD DECLARATIONS ****************************/
static void* heartbeat(void*);

/****************************** GLOBAL ******************************************/

/********************************************************************************/
RESULT startHeartbeat()
{
    RESULT res;

    res = robostixInit();
    if (!FAILED(res))
    {
        res = spawnTask(HEARTBEAT, szTaskName, heartbeat);
    }
    else { printf("Robostix initialization failed.\n"); }

    return res; 
} 
/********************************************************************************/
void stopHeartbeat()
{
    killTask(HEARTBEAT);
} 

/****************************** LOCAL *******************************************/
/*
 * Blips a board LED to permit easy detection of deadlock, coredump, etc
 */
static void* heartbeat(void* foo)
{    
    RESULT res = OK;
    unsigned timeout = 0;
    BOOL ledState = FALSE; 

    while (SHUTDOWN != res)
    {
        res = taskWait(HEARTBEAT, timeout);
        if (res == TIMEOUT) 
        {
            if (ledState)
            {
                ledState = FALSE; 
                timeout = 1500; 
            }
            else 
            {
                ledState = TRUE;
                timeout = 40; 
            }
            robostixLEDSet(BLUE, ledState);   
        }
    }
    
    robostixLEDSet(BLUE, FALSE);

    return 0; 
}

/**@}*/
