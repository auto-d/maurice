/**
 * @file
 * 
 * @brief Definition of log API
 */
#ifndef _LOG_H_
#define _LOG_H_

#include "common.h"    /* BOOL */ 

/** Global to define whether we trace or not... run time enabled/disable */
extern BOOL g_trace; 

/**
 * Log a message out STDIO... prepends the task name if we're in debug mode.  As
 * such you should try to always log a line at a time (i.e. \r\n)... otherwise
 * the output looks like hell).
 *
 * @param s  String to log
 * @param a1 Argument 1 to use for format (if any)
 * @param a2 Argument 2 to use for format (if any)
 * @param a3 Argument 3 to use for format (if any)
 * @param a4 Argument 4 to use for format (if any)
 *
 * @note This could potentially cause a deadlock!
 *       E.g. task 1 gets I/O 
 *            task 2 switches in, and disables the scheduler
 *            task 2 logs, attempts to take I/O and hangs 
 *       Can we verify the BIOS handles this case?
 */
void Log_(const char* s, unsigned int a1, unsigned int a2, unsigned int a3, unsigned int a4); 
/**
 * @note Use the LOG/TRACE macros below in lieu of printf so we can disable
 * serial stuff if necessary!  This includes printfs and associated serial
 * interface code that will grow the binary by ~60KB (yuck!)... since we've only
 * got 125KB RAM on the turret, (and it appears to use ~30KB of RAM to run the
 * SLoader app from the BIOS) you're not likely to have much room leftover for
 * application code when this is compiled in.
 */
/* 
 * In the event we want to completely remove all serial interface funcs, we can
 * compile log stuff as with TRACE below.  Kind of sloppy passing all 4
 * arguments, but it gets the job done. 
 */
#ifndef NO_SERIAL
#define LOG(s)              Log_(s,0,0,0,0)
#define LOG1(s,a1)          Log_(s,a1,0,0,0)
#define LOG2(s,a1,a2)       Log_(s,a1,a2,0,0) 
#define LOG3(s,a1,a2,a3)    Log_(s,a1,a2,a3,0) 
#define LOG4(s,a1,a2,a3,a4) Log_(s,a1,a2,a3,a4)
#else
#define LOG(s)
#define LOG1(s,a1)
#define LOG2(s,a1,a2)
#define LOG3(s,a1,a2,a3)
#define LOG4(s,a1,a2,a3,a4)
#endif
/* Conditional compilation of TRACE statements, these may be excessive and
 * annoying, not to mention waste system resources... so leave them out if we're
 * not in DEBUG mode 
 */
#ifdef DEBUG
#define TRACE(s)              if (g_trace) { LOG(s); }
#define TRACE1(s,a1)          if (g_trace) { LOG1(s,a1); }
#define TRACE2(s,a1,a2)       if (g_trace) { LOG2(s,a1,a2); }
#define TRACE3(s,a1,a2,a3)    if (g_trace) { LOG3(s,a1,a2,a3); }
#define TRACE4(s,a1,a2,a3,a4) if (g_trace) { LOG4(s,a1,a2,a3,a4); }
#else
#define TRACE(s)
#define TRACE1(s,a1)
#define TRACE2(s,a1,a2)
#define TRACE3(s,a1,a2,a3)
#define TRACE4(s,a1,a2,a3,a4)
#endif

#endif
