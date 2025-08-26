/**
 * @file
 * 
 * @brief Definition of task API
 * 
 * @defgroup Task
 * @ingroup Maurice
 */
#ifndef _TASK_H_
#define _TASK_H_

#include <pthread.h>
#include <time.h>
#include "../robostix/shared/Log.h"
#include "common.h"

typedef pthread_mutex_t Mutex; 

#define InitializeMutex(__mutex)  pthread_mutex_init(__mutex, 0)
#define DestroyMutex(__mutex)     pthread_mutex_destroy(__mutex)
//#define Lock(__mutex)             Log("Acquiring mutex %x\n", __mutex); pthread_mutex_lock(__mutex)
#define Lock(__mutex)             pthread_mutex_lock(__mutex)
//#define Unlock(__mutex)           Log("Releasing mutex %x\n", __mutex); pthread_mutex_unlock(__mutex); 
#define Unlock(__mutex)           pthread_mutex_unlock(__mutex); 

/**
 * @addtogroup Task
 * @{ 
 */
typedef void* (*ENTRY_FN)(void *);

/**
 * Common reference for system task IDs
 *
 */
typedef enum
{    
    TASK_INVALID = -1,
    IRPUBLISH = 0,
    HEARTBEAT,
    BRAITENBERG,
    CRASH_AVOIDANCE,
    KBUSM,
    SHELL,
    WANDERER,
    LOCALIZATION,
    LOCALIZATION_SHELL, 
    PLANNER,
    ARBITER,
    /* Add new tasks here */
    NUM_TASKS,
    THIS
} TASK_ID;

/** Poor man's profiler */
#if CFG_PROFILE
#define CHKTIME(x) \
{ \
    struct timespec __t1, __t2; \
    clock_gettime(CLOCK_REALTIME, &__t1); \
    x; \
    clock_gettime(CLOCK_REALTIME, &__t2); \
    Log("--%d.%.9ds [%s]--\n", \
        __t2.tv_sec - __t1.tv_sec, \
        (__t2.tv_nsec > __t1.tv_nsec) ? __t2.tv_nsec - __t1.tv_nsec : __t1.tv_nsec - __t2.tv_nsec, \
        #x); \
}
#else 
#define CHKTIME(x) x
#endif 

/**
 * Spawn a system task
 *
 * @param id       The task ID
 * @param szName   The task name
 * @param unStack  The size of the stack to bestow upon the task (800 minimum!)
 * @param fp       The entry point of the task, as a function pointer
 *
 * @return the result, fool!
 */
RESULT spawnTask(TASK_ID id, char* szName, ENTRY_FN entry);
/**
 * Wait on all "tasks" before completing... and exiting the parent 
 * process... we'll actually never return, since none of the tasks are 
 * designed to exit. Though note the remote control's 'reboot' command will
 * call exit(0);
 */
int waitTasks();
/**
 * Kill an existing task
 *
 * @param id   The task ID
 */
void killTask(TASK_ID id);
/**
 * Get a task descriptor 
 *
 * @param id  The task ID we're looking up
 *
 * @return task name
 */
char* getTaskDesc(TASK_ID id);
/**
 * Core task loop function, permits us to request shutdown
 */
RESULT taskWait(TASK_ID id, unsigned ms);

/** @} */

#endif
