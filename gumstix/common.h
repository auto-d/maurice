/**
 * @file
 * 
 * @brief Common definitions across the system
 * 
 * @defgroup Utility
 * @ingroup Maurice
 */
#ifndef _COMMON_H_
#define _COMMON_H_

#include <inttypes.h>
#include "stdio.h"
#include "stdlib.h"

/**
 * @addtogroup Utility
 * @{
 */

/**
 * Return codes 
 *
 * @note all failures are indicated by negative values, use FAILED to quickly
 * determine whether or not a particular code is a failure
 */
typedef enum
{    
    /* failures */
    LAST_ERROR = -100,         /* last error, test for invalid values   */
    INVALID_ARGUMENT,          /* invalid argument                      */
    NOT_IMPL,                  /* function not implemented              */
    ERROR,                     /* general error                         */
    BUSY,                      /* busy                                  */
    TIMEOUT,                   /* timeout occurred                      */
    HW_ERROR,                  /* hardware error occured                */
    DATA_CORRUPT,              /* data was corrupted                    */
    COMMS_ERROR,               /* communications error                  */
    NOT_INITIALIZED,           /* initialization has not been performed */
    LOCKED,                    /* operation is currently locked         */
    SHUTDOWN,                  /* shutdown request                      */
    NOT_FOUND,                 /* not found                             */
    ALREADY_EXISTS,            /* already exists                        */
    IO_ERROR,                  /* file i/o error occurred               */
    WRONG_VERSION,             /* incompatible version or whatever      */

    /* successful or partially successful indications...  */
    OK    = 0,                 /* success                               */
    PARTIAL_SUCCESS,           /* generic partial success indicator     */
    EMPTY,                     /* err empty or somthin                  */

} RESULT;

/** Whether or not a particular result is a failure */
#define FAILED(r) ((r < 0) ? TRUE : FALSE)

#ifndef BOOL 
typedef unsigned char BOOL;
#define TRUE (1)
#define FALSE (0)
#endif

#define ARRAY_LEN(x) (sizeof(x) / sizeof(x[0]))

#define GETLOWORD(dword) (uint16_t)(dword & 0xFFFF)
#define GETHIWORD(dword) (uint16_t)((dword >> 16) & 0xFFFF) 

#define GETLOBYTE(word) (uint8_t)(word & 0xFF)
#define GETHIBYTE(word) (uint8_t)((word >> 8) & 0xFF) 

#define SETLOBYTE(word, byte) ((word & 0xFF00) | ((uint16_t)byte & 0x00FF))
#define SETHIBYTE(word, byte) ((word & 0x00FF) | ((uint16_t)byte << 8))

#define MAX_PATH 260

extern int gVerbose;
extern int gDebug;
extern int gQuiet;

extern int gInteractive; 
#define INTERACTIVE_BREAK if (gInteractive) { printf("[*]"); getchar(); }

#define min(a, b) (((a) < (b)) ? (a) : (b))
#define max(a, b) (((a) > (b)) ? (a) : (b))

/** @} */
#endif
