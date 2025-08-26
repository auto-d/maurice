/**
 * @file
 * 
 * @brief Implements a wandering behavior
 */

#include "common.h"
#include "wanderer.h"
#include "motion.h"
#include "task.h"
#include "log.h"
#include "camera.h"
#include "vision.h"
#include "rand.h"

/**
 * @addtogroup Wanderer
 * @{
 */

/****************************** DATA ********************************************/
static char* szTaskName = "Wanderer";

/****************************** FORWARD DECLARATIONS ****************************/
static void* wanderer(void*);
/****************************** GLOBAL ******************************************/

/********************************************************************************/
RESULT startWanderer(BOOL newTask)
{
    RESULT res = ERROR; 

    res = robostixInit();
    if (!FAILED(res))
    {
        motionInit(0, TRUE, TRUE, OPTIMAL); 
        randInit(); 
        
        if (newTask)
        {
            res = spawnTask(WANDERER, szTaskName, wanderer);
        }
        else { wanderer(0); }
    }
    else { LogError("Failed to start robostix\n"); }

    return res;
}
/********************************************************************************/
void stopWanderer()
{
    killTask(WANDERER); 
};

/****************************** LOCAL *******************************************/

/**
 * Wandering task...
 */
static void* wanderer(void* foo)
{
    RESULT res = OK;
    unsigned timeout = 0;
    MOVEMENT mvmts[3] = { TURN_LEFT, TURN_RIGHT, MOVE_FWD };
    MOVEMENT mvmt = TURN_LEFT;
    MOVEMENT lastTurn = TURN_LEFT; 
    int duration; 
    int i = 0; 

    while (SHUTDOWN != res)
    {
        /** @todo implement wandering intelligently */
        res = taskWait(WANDERER, timeout);
        if (res == TIMEOUT) 
        {
            duration = 300 + (randI() % 5) * 40; 
            
            switch (randI() % 3) 
            {
            case 0: 
                mvmt = randI() % 2;
                if (LOCKED == moveT(mvmt, (randI() % 2) * 10 + 50, duration))
                {
                    moveT((mvmt + 1) % 2,  50, 1000); 
                }
                else { lastTurn = mvmt; } 

                break; 
            case 1:
            case 2:
                if (LOCKED == moveT(MOVE_FWD, (randI() % 2) * 10 + 27, duration + 300))
                {
                    moveT(lastTurn,  50, 1700); 
                }

                break;
            }
        }
    }

    printf("Wanderer task exiting...");
}

/** @} */
