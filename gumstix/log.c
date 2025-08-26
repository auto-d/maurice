/**
 * @file
 * 
 * Houses the task API implementation
 */

#include "common.h"
#include "log.h"

/** Controls whether or not the TRACE events get logged */
BOOL g_trace = TRUE; 

/********************************************************************************/
void Log_(const char* s, unsigned int a1, unsigned int a2, unsigned int a3, unsigned int a4) 
{
#ifdef DEBUG
    //printf("%s: ", getTaskDesc(THIS)->oPtrTextID);
#endif
    fprintf(stderr, s, a1, a2, a3, a4);
}

