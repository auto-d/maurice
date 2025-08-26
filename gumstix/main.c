/**
 * @file
 * 
 * @brief Houses the launcher task that initializes the system and exits.
 *
 * @defgroup Maurice
 * @defgroup Behaviors
 * @ingroup  Maurice
 */

#include <unistd.h>
#include <stdio.h>
#include "common.h"
#include "task.h"
#include "heartbeat.h"
#include "shell.h"
#include "log.h"
#include "robostix.h"

/** 
 * @addtogroup Maurice
 * @{  
 */

/**
 * Print program usage
 */
void usage()
{
    printf("\nUsage: maurice [options]\n"); 
    printf("  -a  autonomous mode, invokes the wanderer immediately and starts localizing\n");
    printf("  -i  interactive mode, invokes the shell only (this is the default behavior)\n"); 
    printf("  -s  single threaded mode, runs the wanderer on the main thread and nothing else\n"); 
    printf("\n");
}

#include <signal.h>

/* 
 * Ensure any critical shutdown is handled on SIGINT
 */
void sigint_handler (int sig) 
{
    printf("\nCaught SIGINT, stopping motors...\n");

    //stopWanderer(); 
    //stopCrashAvoidance(); 
    //stopHeartbeat(); 

    /**@bug no synchronization on motion API, so a race exists when attempting to stop here */
    //stop(); 
    exit(0); 
}

/**
 * Process entry...

 * @return result of initialization 
 */
extern void visionInit(); 
extern void vision_dumpCHDatabase();

int main(int argc, char** argv)
{
    int status = -1;

    gQuiet   = 0;
    gVerbose = 1;
    gDebug   = 0;
    gInteractive = 0;

    /*
     * Catch SIGINT (ctrl+c)
     */
    //signal (SIGINT, sigint_handler);

    /*
     * Do za stuff
     * 
     * Note we set stdin to unbuffered for interactive mode.  Some
     * commands available in the shell (e.g. drive) require this.
     * Must be performed prior to any other activiy on stdin     
     */
    switch(getopt(argc, argv, "ais"))
    {
    case 'a':
        printf("[Autonomous mode]\n\n"); 
        //gInteractive = 1; 
        startHeartbeat();
        startCrashAvoidance();        
        startWanderer(TRUE); 
        startLocalizationShell(); 
        break; 
    case 's':
        printf("[Single threaded mode]\n\n"); 
        gInteractive = 1;
        startWanderer(FALSE); 
        break; 
    case -1:
    case 'i':
        printf("[Interactive mode]\n\n");
        //setbuf(stdin, 0);
        startShell();
        break;
    case '?':
    default:
        printf("Unsupported option, %c.\n", optopt); 
        usage(); 
        break;
    } 
    
    /*
     * Wait for all threads to terminate
     */
    waitTasks(); 
    
    return status;
}

/**@}*/
