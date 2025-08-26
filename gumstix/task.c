/**
 * @file
 * 
 * @brief Houses the task API implementation
 */

#define _MULTI_THREADED /* mandatory ... tells pthreads to do the real thing */
#include <sched.h>
#include <pthread.h>
#include <errno.h>
#include <sys/timeb.h>

#include "task.h"
#include "common.h"
#include "../robostix/shared/Log.h"

/**
 * @addtogroup Task
 * @{
 */

/**
 * Task state info
 */
typedef struct
{
    pthread_t       tid; 
    char*           szName; 
    pthread_cond_t  cond;
    pthread_mutex_t mutex;
    RESULT          res;
} TASK;
/**
 * Track all tasks...
 */
TASK g_tasks[NUM_TASKS] = {0};

static const int64_t NS_PER_MS = 1000000;
static const int64_t NS_PER_S  = 1000000000;
static const int     MS_PER_S  = 1000;

/********************************************************************************/
struct timespec* initTimeout(struct timespec* time, int ms)
{
    struct timeb now;
    int64_t ns, s;

    ftime(&now);
    s = ms / MS_PER_S; 
    ms = ms % MS_PER_S; 

    LogDebug(" current time: %d %d\n", now.time, (now.millitm % 1000) * NS_PER_MS);

    ns = ((int64_t) (ms + now.millitm)) * NS_PER_MS;
    if (ns >= NS_PER_S)
    {
        s += now.time + 1;
        ns %= NS_PER_S;
    }
    else
    {
        s += now.time;
    }

    LogDebug(" added %d, got %d %d\n", ms, s, ns);
    time->tv_nsec = (long)ns;
    time->tv_sec = (long)s;

    return time;
}
/******************************************************************************/
RESULT spawnTask(TASK_ID id, char* szName, ENTRY_FN entry)
{
    RESULT res;
    TASK* task = &g_tasks[id]; 

    Log("Starting %s task...\n", (int)szName);

    /**@todo make these mutex'es reentrant with initparms*/
    pthread_cond_init(&task->cond, 0); 
    pthread_mutex_init(&task->mutex, 0); 
    task->szName = szName;
    task->res = OK; 

    if (!pthread_create(&task->tid, 0, entry, 0))
    {
        res = OK;
    }
    else 
    {
        /**@todo cleanup after failed tasks */
        res = ERROR; 
        LogError("Failed to start task %s.\n", (int)szName); 
    } 

    return res; 
}
/******************************************************************************/
RESULT waitTasks(void)
{
    unsigned int i;

    for (i = 0; i < NUM_TASKS; i++)
    {
        if (g_tasks[i].tid) { pthread_join(g_tasks[i].tid, 0); }
    }
    return OK; 
};    
/******************************************************************************/
void killTask(TASK_ID id)
{
    TASK* task = &g_tasks[id];

    Log("Shutting down %s task...\n", (int)task->szName); 

    pthread_mutex_lock(&task->mutex);
    task->res = SHUTDOWN; 
    pthread_cond_signal(&task->cond);
    pthread_mutex_unlock(&task->mutex);
}
/******************************************************************************/
char* getTaskDesc(TASK_ID id)
{
    char* szName = 0; 

    if (id < NUM_TASKS)
    {
        szName = g_tasks[id].szName; 
    }
    else { LogError("Invalid task ID (%d)\r\n", id); }

    return szName; 
}
/******************************************************************************/
RESULT taskWait(TASK_ID id, unsigned ms)
{
    TASK* task; 
    RESULT res = SHUTDOWN; 
    struct timespec timeout;

    task = &g_tasks[id]; 

    pthread_mutex_lock(&task->mutex);	
    initTimeout(&timeout, ms); 

    switch (pthread_cond_timedwait(&task->cond, &task->mutex, &timeout))
    {
        /**/
    case ETIMEDOUT:
        res = TIMEOUT; 
        break; 
        /**/
    case EINVAL:
        LogError("The value specified by abstime is invalid.\n");
        break; 
        /**/
    case EPERM:
        LogError("The mutex was not owned by the current thread at the time of the call.\n"); 
        break; 
        /**/
    case 0: 
        if (task->res == SHUTDOWN)
        {
            Log("Shutdown signalled, exiting...\n");
            res = SHUTDOWN; 
        }
        else { LogError("Bizarro case in thread loop, cond signalled but SHUTDOWN not set!\n"); }
        break; 
        /**/
    default:
        LogError("Unexpected condition wait result!\n"); 
        break; 
    }

    pthread_mutex_unlock(&task->mutex);

    return res; 
}
/** @} */
