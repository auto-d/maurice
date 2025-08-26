/*******************************************************************************
 *
 *   This program is free software; you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation; either version 2 of the License, or
 *   (at your option) any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *   GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *   along with this program; if not, write to the Free Software
 *   Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */
/**
 * @file
 *
 * @brief Maurice mini-shell specifics... grants motor and camera capabilities
 * from terminal connection.  Poifect for conducting unit-tests and 
 * inspecting state, behaviors, etc...
 */
#include <stdio.h>
#include <unistd.h>
#include <termios.h>
#include <sys/types.h>
#include <sys/reboot.h>
#include <sys/wait.h>
#include <errno.h>
#include "common.h"
#include "shell.h"
#include "string.h"
#include "task.h"
#include "log.h"
#include "motion.h"
#include "wanderer.h"
#include "camera.h"
#include "robostix.h"
#include "rand.h"
#include "localize.h"
/**
 * @addtogroup Shell
 * @{
 */

/**
 * @brief Map a textual command to a command handler
 */
typedef struct comm2fn
{
    char* command;       /**< The textual command to match */
    void  (*handler)();  /**< The handler function to invoke */
    void* child;         /**< A child COMM2FN menu, if any */
} COMM2FN;

static void* shell(void*);

/* [DEFINE THE COMMAND HIERARCHY] ***********************************************/


/*
 * Mapping stuffs
 */

void map_recordPosition();
void map_recordMap();

COMM2FN mapMap[] =
{
    {"r",             map_recordPosition,     0 },
    {"recordmap",     map_recordMap,          0 },
    /* Note null terminated... must be maintained.  Add new commands above */
    {0,               0,                0 }    
};

/*
 * Wandering behavior
 */
void wander_start(); 
void wander_stop(); 

COMM2FN wanderMap[] =
{
    {"start",      wander_start,   0 },
    {"stop",       wander_stop,    0 },
    /* Note null terminated... must be maintained.  Add new commands above */
    {0,            0,              0 }
};

/*
 * Robostix commands
 *
 *   Various stuffs
 */
void rs_shell(); 
void rs_load_i2c();
void rs_load_uisp(); 
void rs_reset(); 
void rs_setLogging(); 
void rs_getLEDs(); 
void rs_toggleLEDs(); 

COMM2FN rsMap[] =
{
    {"shell",      rs_shell,       0 },
    {"loadi2c",    rs_load_i2c,    0 },
    {"loaduisp",   rs_load_uisp,   0 },
    {"reset",      rs_reset,       0 },
    {"log",        rs_setLogging,  0 }, 
    {"getleds",    rs_getLEDs,     0 },
    {"toggleleds", rs_toggleLEDs,  0 }, 
    /* Note null terminated... must be maintained.  Add new commands above */
    {0,            0,              0 }
};

/*
 * Motor encoder testing
 */
void encoder_get(); 
void encoder_reset(); 

COMM2FN encoderMap[] =
{
    {"get",        encoder_get,    0 },
    {"reset",      encoder_reset,    0 },
    /* Note null terminated... must be maintained.  Add new commands above */
    {0,            0,              0 }
};

/*
 * Motor testing
 */
void motor_setSpeed(); 

COMM2FN motorMap[] =
{
    {"setspeed",  motor_setSpeed,  0 },
    /* Note null terminated... must be maintained.  Add new commands above */
    {0,            0,              0 }
};

/*
 * Proximity sensor testing
 */
void prox_show();

COMM2FN proximityMap[] =
{
    {"show",        prox_show,     0 },
    /* Note null terminated... must be maintained.  Add new commands above */
    {0,            0,              0 }
};

/*
 * Camera commands 
 *
 *   This stuff pretty much has a 1-1 mapping to the K6300 KNET commands and
 *   likewise K6300 KBus commands we've implemented
 */

/** 
 * @todo prefix all functions with the file name they're defined in?
 */
void cam_getImage();
void cam_writeImage();
void cam_writeRawImage(); 
void cam_getHistogram();
void cam_shell();
void cam_setDisplayResolution(); 
void cam_makeHistogram(); 
void cam_setBufferedMode(); 
void cam_readFrame(); 
void cam_setPixelDifferencingMode(); 

COMM2FN cameraMap[] =
{
    {"getimg",     cam_getImage,     0 },
    {"writeimg",   cam_writeImage,   0 },
    {"writerawimg",cam_writeRawImage,0 },
    {"shell",      cam_shell,        0 }, 
    {"setrez",     cam_setDisplayResolution, 0 }, 
    {"gethist",    cam_getHistogram, 0 }, 
    {"makehist",   cam_makeHistogram, 0 },
    {"bmode",      cam_setBufferedMode, 0 },
    {"readframe",  cam_readFrame,    0 },
    {"pdmode",     cam_setPixelDifferencingMode,  0 },
    /* Note null terminated... must be maintained.  Add new commands above */
    {0,            0,                0 }    
};

/*
 * Vision commands 
 */
void vision_createCHDatabase();
void vision_dumpCHDatabase(); 
void vision_statCHDatabase();
void vision_getSmooth(); 
void vision_getEdge(); 
void vision_makeNoise(); 
void vision_writeSmooth(); 
void vision_writeEdge(); 
void vision_copyImageLibrary(); 

COMM2FN visionMap[] =
{
    {"createchd",  vision_createCHDatabase,     0 },
    {"dumpchd",    vision_dumpCHDatabase,       0 },
    {"statchd",    vision_statCHDatabase,       0 },
    {"smooth",     vision_getSmooth,            0 },
    {"edge",       vision_getEdge,              0 },
    {"makenoise",  vision_makeNoise,            0 },
    {"writesm",    vision_writeSmooth,          0 }, 
    {"writeedge",  vision_writeEdge,            0 }, 
    {"copyimglib", vision_copyImageLibrary,     0 }, 
    /* Note null terminated... must be maintained.  Add new commands above */
    {0,            0,                           0 }    
};

/*
 * Debug commands
 */
void dbg_toggleHeartbeat(); 
void dbg_setLogging(); 
void dbg_memTest();
void dbg_rand();
void dbg_randTest();

COMM2FN debugMap[] =
{
    {"togglehb",   dbg_toggleHeartbeat,  0 },
    {"log",        dbg_setLogging, 0 },
    {"memtest",    dbg_memTest,    0 },
    {"rand",       dbg_rand,       0 },
    {"randtest",   dbg_randTest,   0 },
    /* Note null terminated... must be maintained.  Add new commands above */
    {0,            0,              0 }
};

/**@note the following are available but not wired up through the shell.  we can
   still use the i2c-io GS prog to query these, so don't see a need to add support 
   here

   int I2C_IO_CheckVersion( const I2C_IO_Info_t *info );
   int I2C_IO_GetInfo( int i2cDev, I2C_IO_Info_t *info );
   int I2C_IO_GetGPIO( int i2cDev, uint8_t portNum, uint8_t *pinVal );
   int I2C_IO_SetGPIO( int i2cDev, uint8_t portNum, uint8_t pinMask, uint8_t pinVal );
   int I2C_IO_GetGPIODir( int i2cDev, uint8_t portNum, uint8_t *pinVal );
   int I2C_IO_SetGPIODir( int i2cDev, uint8_t portNum, uint8_t pinMask, uint8_t pinVal );
   int I2C_IO_GetADC( int i2cDev, uint8_t mux, uint16_t *adcVal );
   int I2C_IO_ReadReg8( int i2cDev, uint8_t reg, uint8_t *regVal );
   int I2C_IO_ReadReg16( int i2cDev, uint8_t reg, uint16_t *regVal );
   int I2C_IO_WriteReg8( int i2cDev, uint8_t reg, uint8_t regVal );
   int I2C_IO_WriteReg16( int i2cDev, uint8_t reg, uint16_t regVal );
*/

void party_dance();
void party_sing(); 

COMM2FN partyMap[] =
{
    {"dance",  party_dance, 0 },
    {"sing",   party_sing,  0 },
    /* Note null terminated... must be maintained.  Add new commands above */
    {0,            0,              0 }
};


/*
 * Root commands
 */
void help();
void stoop(); 
void map(); 
void drive();
void robostix();
void wander(); 
void encoders(); 
void motor(); 
void proximity();
void camera();
void vision(); 
void dbg();
void party(); 
void rebooot();

COMM2FN commandMap[] =
{
    {"help",       help,       0                 },
    {"map",        map,        (void*)mapMap     },
    {"wander",     wander,     (void*)wanderMap  },
    {"drive",      drive,      0                 },
    {"rs",         robostix,   (void*)rsMap      },
    {"enc",        encoders,   (void*)encoderMap },
    {"mot",        motor,      (void*)motorMap   },
    {"prox",       proximity,  (void*)proximityMap },
    {"cam",        camera,     (void*)cameraMap  },
    {"vision",     vision,     (void*)visionMap  },
    {"dbg",        dbg,        (void*)debugMap   },
    {"reboot",     rebooot,    0                 },
    {"quit",       stoop,      0                 },
    {"party",      party,      (void*)partyMap   },
    /* Note null terminated... must be maintained.  Add new commands above */
    {0,            0,          0                 }
};

/* [~DEFINE THE COMMAND HIERARCHY] **********************************************/

/* Robot motion keys. */
#define KEY_FWD     'w'
#define KEY_BWD     's'
#define KEY_LFT     'a'
#define KEY_RGT     'd'

#define KEY_SPD_UP  '+'
#define KEY_SPD_DN  '-'
#define KEY_EXIT    '~'

#define KEY_ONE_SHOT 'o'
#define KEY_CONTINUOUS 'c'

#define	SPEED_STEP 10
#define SPEED_DEFAULT (2 * SPEED_STEP)

static char* szTaskName = "Shell";
/** Number of lines in the command buffer */
#define	IN_BUFFER 100 
/** Number of lines in the path buffer */
#define PATH_BUFFER 80

#define HELP_CMD "?"  /**<#define for use in static initialization below*/
static const char* BACK_CMD   = "<";
static const char* PROMPT     = "maurice"; 
static const char* STOP_CMD   = "quit"; 

#ifdef DEBUG
static char* SPLASHSCREEN =
"\n\n\
                     ..:::::::::..\n\
                ..:::aad8888888baa:::..\n\
             .::::d:?88888888888?::8b::::.\n\
           .:::d8888:?88888888??a888888b:::.\n\
         .:::d8888888a8888888aa8888888888b:::.\n\
        ::::dP::::::::88888888888::::::::Yb::::\n\
       ::::dP:::::::::Y888888888P:::::::::Yb::::\n\
      ::::d8:::::::::::Y8888888P:::::::::::8b::::\n\
     .::::88::::::::::::Y88888P::::::::::::88::::.\n\
     :::::Y8baaaaaaaaaa88P:T:Y88aaaaaaaaaad8P:::::\n\
     :::::::Y88888888888P::|::Y88888888888P:::::::\n\
     ::::::::::::::::888:::|:::888::::::::::::::::\n\
     `:::::::::::::::8888888888888b::::::::::::::'\n\
      :::::::::::::::88888888888888::::::::::::::\n\
       :::::::::::::d88888888888888:::::::::::::\n\
        ::::::::::::88::88::88:::88::::::::::::\n\
         `::::::::::88::88::88:::88::::::::::'\n\
           `::::::::88::88::P::::88::::::::'\n\
             `::::::88::88:::::::88::::::'\n\
                ``:::::::::::::::::::''\n\
                     ``:::::::::''\n\n";
#else
static char* SPLASHSCREEN = 
"\n\n\
                   ._,.\n\
               \"..-..pf.\n\
              -L   ..#'\n\
            .+_L  .\"]#\n\
            ,'j' .+.j`                 -'.__..,.,p.\n\
           _~ #..<..0.                 .J-.``..._f.\n\
          .7..#_.. _f.                .....-..,`4'\n\
          ;` ,#j.  T'      ..         ..J....,'.j`\n\
         .` ..\"^.,-0.,,,,yMMMMM,.    ,-.J...+`.j@\n\
        .'.`...' .yMMMMM0M@^=`\"\"g.. .'..J..\".'.jH\n\
        j' .'1`  q'^)@@#\"^\".`\"='BNg_...,]_)'...0-\n\
       .T ...I. j\"    .'..+,_.'3#MMM0MggCBf....F.\n\
       j/.+'.{..+       `^~'-^~~\"\"\"\"'\"\"\"?'\"``'1`\n\
       .... .y.}                  `.._-:`_...jf\n\
       g-.  .Lg'                 ..,..'-....,'.\n\
      .'.   .Y^                  .....',].._f\n\
      ......-f.                 .-,,.,.-:--&`\n\
                                .`...'..`_J`\n\
                                .~......'#'\n\
                                '..,,.,_]`\n\
                                .L..`..``.\n\n";
#endif


static const char* PATH_DELIM = "/";     /**< must be just a single char long!*/
static const char UISP_FILE_ARG[] = "if="; 

const MOTOR_ID motors[5] = { FRONT_LEFT, FRONT_RIGHT, REAR_LEFT, REAR_RIGHT, 0 };

int gInteractive; 

#define DEFAULT_IMAGE_LIBRARY "/mnt/cf/gumstix/image_library"
#define DEFAULT_CH_LIBRARY    "/mnt/cf/gumstix/ch_library"
/****************************** GLOBAL ******************************************/
RESULT startShell()
{
    RESULT res = ERROR; 

    res = robostixInit();
    if (!FAILED(res))
    {
        res = cameraInit(); 
        if (!FAILED(res))   
        { 
            randInit(); 
            spawnTask(SHELL, szTaskName, shell); 
        }
        else { printf("Camera initialization failed.\n"); }
    }
    else { printf("Robostix initialization failed.\n"); }

    return res; 
}
/********************************************************************************/
void stopShell()
{
    killTask(SHELL); 
};

/****************************** LOCAL *******************************************/

static void dumpCmd(COMM2FN* cmdMap, unsigned char level); /*<forward declaration*/

/********************************************************************************/
RESULT getLine(char* buffer, int size)
{
    int terminate;
    int i;
    char in;
    RESULT res; 
    
    i = 0;
    terminate = FALSE;
    res = OK; 

    memset(buffer, 0, size); 

    /*
     * Grab characters until we have a complete line 
     */
    while ((terminate == FALSE) && (i < size))
    {
        /*
         * Escape character table, for reference... 
         *
         * Character 		ASCII 	ASCII Value 	Escape Sequence
         * Newline 		NL (LF) 10	 	\n
         * Horizontal tab 	HT 	9 		\t
         * Vertical tab 	VT 	11	 	\v
         * Backspace 		BS 	8 		\b
         * Carriage return 	CR 	13	 	\r
         * Formfeed 		FF 	12 		\f
         * Alert 		BEL 	7 		\a
         * Backslash 		\ 	92 		\\
         * Question mark 	? 	63 		\?
         * Single quote 	' 	39 		\'
         * Double quote 	" 	34 		\"
         * Octal number 	ooo 	-- 		\ooo
         * Hex number 		hhh 	-- 		\xhhh
         * Null character 	NUL 	0 		\0
         */
        switch (in = getc(stdin))
        {
        case '\b':
            /* 
             * Backspace, delete last character 
             */
            if (i != 0)
            {
                buffer[--i] = 0x0;
            }
            break;
        case '\r':
        case '\n':
            /* 
             * Carriage return or linefeed... line complete, null terminate and
             * finish
             */
            buffer[i++] = 0x0;
            terminate = TRUE;
            break;
        default:
            /* 
             * Non control characters, capture... 
             */
            buffer[i++] = in;
            //printf("%c", in);
            break;
        }
    }

    /* 
     * If we ran out of buffer before receiving a terminator, return error 
     */
    if ((OK == res) && !terminate) { res = ERROR; }

    return res; 
}
/** ****************************************************************************
 * Recursive command parser and all around neat function.  Operates off the
 * COMM2FN maps that describe the command hierarchy
 *
 * @param cmdMap  Pointer to a legit command map to parse... must *not* be null!
 *
 * @note We have no mechanism for passing arguments to any of these commands, we
 * should probably implement this sort of thing at some future date.  At the
 * moment we can get by.  Requires tokenization after the getLine call... also
 * would need to add the number of arguments to the COMM2FN struct.
 */
static void parseCmd(COMM2FN *cmdMap)
{
    static char buffer[IN_BUFFER];
    static char path[PATH_BUFFER];
    static RESULT res; 
    unsigned char handled, i; 

    /*
     * Read a line, map to a command and execute if a match is found (oh and
     * recursing if we find a child), otherwise rinse and repeat. 
     *
     * Note we assume we have a good pointer argument here (check is
     * actually done before recursing to save the extra function call).
     */
    while (1)
    {
        handled = FALSE; 

        printf("%s:%s%s> ", PROMPT, PATH_DELIM, path);
            
        res = getLine(buffer, IN_BUFFER);

        //printf("\n");
        if (!FAILED(res))
        {            
            for (i = 0; cmdMap[i].command && !handled; ++i)
            {
                if (0 == strcmp(cmdMap[i].command, buffer))
                {
                    cmdMap[i].handler();

                    if (cmdMap[i].child)
                    {
                        /*
                         * Append the command to the path with a
                         * thingy, then chop it off when we leave that level...
                         */
                        strcat(path, cmdMap[i].command);
                        strcat(path, PATH_DELIM);

                        parseCmd(cmdMap[i].child);

                        path[strlen(path) - (strlen(cmdMap[i].command) + 1)] = '\0';
                    }

                    handled = TRUE;
                }
            }


            /*
             * If we didn't match to a command, and user actually entered
             * something other than whitespace, check against the cmd level
             * independent operations.   This could be prettier... apologies
             * (little ones).
             */
            if (!handled && (buffer[0] != 0))
            {
                if (0 == strcmp(buffer, HELP_CMD))
                {
                    dumpCmd(cmdMap, 1);
                }
                else if (0 == strcmp(buffer, BACK_CMD))
                {
                    break;
                }
                else if (0 == strcmp(buffer, STOP_CMD))
                {
                    stoop(); 
                }
                else { printf("Command '%s' not found!\r\n", buffer); }
            }
        }
        else { printf("Input buffer size (%d) exceeded!\r\n", IN_BUFFER); }
    }
}
/** ****************************************************************************
 * Process serial commands and execute, woopee!
 */
void* shell(void* foo)
{
    RESULT res = OK; 

    printf(SPLASHSCREEN);
    printf("\r\n");
    printf("Built %s on %s.\n", __TIME__, __DATE__); 
    printf("\n");
    printf("Shell enabled ('%s' for command reference," \
           "'%s' to back up a level)\n", HELP_CMD, BACK_CMD);
    
    /* 
     * Parse commands until we cain't parse 'em no mo'!  
     *
     * @bug woops, parsecmd loops also, so we won't actually quit
     * out when the task is shut down... immediately anyway, probably require
     * the user to drop out to the lowest command level, ick. 
     */
    while (SHUTDOWN != res)
    {
        res = taskWait(SHELL, 0);
        if (res == TIMEOUT) 
        {
            parseCmd(commandMap); 
        }
    }

    printf("Shell task exiting..."); 

    return 0; 
}


/** ****************************************************************************
 * Recursive command dumper...
 *
 * @param cmdMap  The command mapping to dump
 * @param level   The level of depth to start at (only affects indentation)
 */
static void dumpCmd(COMM2FN* cmdMap, unsigned char level)
{
    unsigned char i; 

    if (cmdMap)
    {
        /*
         * As long as we have a valid map, walk it, print the command (injecting
         * some fodder for readability according to the depth of the tree) and
         * recursing if we find a child...
         */
        for (; cmdMap->command; ++cmdMap)
        {            
            for (i = 0; i < level; ++i) { printf("  "); }
            printf(" - ");
            
            printf("%s\n", cmdMap->command);

            if (cmdMap->child)
            {
                dumpCmd(cmdMap->child, level + 1);
            }
        }
    }
}

/** **************************************************************************** 
 * Help, what else!  Dump the command hierarchy...
 */
void help()
{
    //printf("Command tree...\n");
    //dumpCmd(commandMap, 1);

    printf("\n");

    printf("'%s' shows command reference\n", HELP_CMD);
    printf("'%s' to back up a level\n", BACK_CMD);

    printf("\n");
}
/** **************************************************************************** 
 * Help, what else!  Dump the command hierarchy...
 */
ImageLibrary g_library;

void map()
{
    RESULT res; 
    char buffer[IN_BUFFER];

    printf("Directory to create [default %s]: ", DEFAULT_IMAGE_LIBRARY);
    res = getLine(buffer, IN_BUFFER);
    if (!FAILED(res))
    {
        if (buffer[0] != '/')
        {
            strcpy(buffer, DEFAULT_IMAGE_LIBRARY); 
        }

        printf(" Storing images to %s.\n", buffer); 
            
        res = imageLibraryOpen(buffer, &g_library); 
        if (NOT_FOUND == res) 
        {
            res = imageLibraryCreate(buffer, &g_library); 
        }        
    }
}
/** **************************************************************************** 
 *
 */
void map_recordPosition()
{
    char buffer[IN_BUFFER];
    IMAGE img = {0}; 
    Pose p;
    
    printf("Enter x (inches): "); 
    getLine(buffer, IN_BUFFER); 
    p.x = atoi(buffer) * MM_PER_INCH;
    
    printf("Enter y (inches): "); 
    getLine(buffer, IN_BUFFER); 
    p.y = atoi(buffer) * MM_PER_INCH;

    printf("Enter orientation (degrees): "); 
    getLine(buffer, IN_BUFFER); 
    p.theta = atoi(buffer) * TICKS_PER_DEGREE; 

    cameraGrabFrame(&img);
    imageLibraryAddEntry(&g_library, &img, &p);
}
/** **************************************************************************** 
 *
 */
void map_recordMap()
{
    char buffer[IN_BUFFER];

    IMAGE img = {0}; 
    IMAGE imgOccupied = { RGB, 0, 0, 0 }; 
    Pose p; 

    img.color = RGB; 

    for (p.y = MAP_INITIAL_OFFSET; p.y <= ENV_BOUND_Y_MM; p.y += MAP_DISPLACEMENT_INCREMENT)
    {
        for (p.x = MAP_INITIAL_OFFSET; p.x <= ENV_BOUND_X_MM; p.x += MAP_DISPLACEMENT_INCREMENT)
        {
            printf("Move robot to: %fx\" %fy\"... \n", p.x * INCHES_PER_MM, p.y * INCHES_PER_MM);  
            printf(" Enter to continue or \'x\' if occupied: ");
            if (!FAILED(getLine(buffer, IN_BUFFER)))
            {
                if ('x' != buffer[0])
                {   
                    for (p.theta = 0; p.theta < MAX_THETA; p.theta += MAP_ANGLE_INCREMENT)
                    {
                        printf("Orient robot to %d degrees... \n", p.theta / TICKS_PER_DEGREE);  
                        printf(" Enter to continue: ");

                        getLine(buffer, IN_BUFFER); 

                        cameraGrabFrame(&img);
                        imageLibraryAddEntry(&g_library, &img, &p);
                    }
                }
                else 
                { 
                    printf(" Skipped entry\n"); 
                    imageLibraryAddEntry(&g_library, &imgOccupied, &p); 
                } 
            }
            else { printf(" Failed to get line from stdin!\n"); }
        }
    }
}
/** ****************************************************************************
 * Go to raw i/o mode
 */
void setRaw(int fd, struct termios* old) 
{
    tcgetattr(fd, old);
    struct termios new;

    memcpy(&new, old, sizeof(old)); 

    cfmakeraw(&new); 

    tcsetattr(fd, TCSANOW, &new);
}
/** ****************************************************************************
 * Revert from raw i/o mode
 */
void unsetRaw(int fd, const struct termios* old) 
{
    tcsetattr(fd, TCSANOW, old);
}
/** ****************************************************************************
 * Robot motion control handler... allows the user to drive the robot around
 * with the keyboard
 */
void drive()
{
    const char TURN_BONUS = 3; 
    Pose p = {0};

    char buffer[IN_BUFFER]; 
    struct termios old;
    int done, update, delay; 

    signed char speed;
    MOVEMENT mvmt;
    char c;
    int count = 0; 
    
    FeatureType f = OPTIMAL; 

    BOOL localize = TRUE;
    BOOL modelError = TRUE; 

    speed = SPEED_DEFAULT;
    done  = FALSE;
    mvmt  = STOP;

    /*
     * Read key presses, set the appropriate motor speeds and then update the
     * motors...
     */
    printf("Motor control enabled\n");

    printf("  %c - moves forward\r\n", KEY_FWD);
    printf("  %c - moves backward\n", KEY_BWD);
    printf("  %c - turns right\n", KEY_RGT);
    printf("  %c - turns left\n", KEY_LFT);
    printf("  %c - increases motor speed\n", KEY_SPD_UP);
    printf("  %c - decreases   \"    \"\n", KEY_SPD_DN);
    printf("  %c - one shot particle logging\n", KEY_ONE_SHOT); 
    printf("  %c - continuous particle logging\n", KEY_CONTINUOUS); 
    printf("  %c - quits\n\n", KEY_EXIT);

    
    LogVerbose("Feature to use [(c)olor | (s)moothed color | (e)dge | (o)ptimal]: "); 
    getLine(buffer, IN_BUFFER); 
    switch (buffer[0])
    {
    case 'c': 
        printf("[*] Using feature type: COLOR\n"); 
        f = COLOR_HISTOGRAM; 
        break; 
    case 's':
        printf("[*] Using feature type: AVERAGED COLOR\n"); 
        f = SMOOTH_HISTOGRAM;
        break; 
    case 'e':
        printf("[*] Using feature type: EDGE\n"); 
        f = EDGE_HISTOGRAM; 
        break; 
    case 'o':
        printf("[*] Using feature type: BLEND\n"); 
        f = OPTIMAL; 
        break; 
    default: 
        printf("Invalid selection, defaulting to OPTIMAL.\n"); 
        f = OPTIMAL;
        break; 
    }

    LogVerbose("Localization mode [(t)rack position | (g)lobal | (m)anual]: "); 
    getLine(buffer, IN_BUFFER); 
    if ('t' == buffer[0])
    {
        delay = 1000; 
        p.x = 72 / INCHES_PER_MM;
        p.y = 16 / INCHES_PER_MM; 
        p.theta = 90 * TICKS_PER_DEGREE;
        localize = TRUE; 
        modelError = TRUE;
    }
    else if ('g' == buffer[0])
    {
        delay = 1000; 
        localize = TRUE; 
        modelError = TRUE;
    }
    else
    {   
        printf("Manual entry mode...\n\nSet command delay (ms): "); 
        getLine(buffer, IN_BUFFER);
        delay = atoi(buffer);

        printf("Use default position? [(y) | n]: "); 
        getLine(buffer, IN_BUFFER); 
        if ('n' == buffer[0])
        {
            printf("Enter initial position? [y | (n)]: "); 
            getLine(buffer, IN_BUFFER); 
            if ('y' == buffer[0])
            {
                printf("Enter x displacement (inches): "); 
                getLine(buffer, IN_BUFFER); 
                p.x = atoi(buffer) / INCHES_PER_MM; 
            
                printf("Enter y displacement (inches): "); 
                getLine(buffer, IN_BUFFER); 
                p.y = atoi(buffer) / INCHES_PER_MM; 
            
                printf("Enter angle (degrees): "); 
                getLine(buffer, IN_BUFFER); 
                p.theta = atoi(buffer) * TICKS_PER_DEGREE;
            }
        } 
        else 
        { 
            p.x = 72 / INCHES_PER_MM;
            p.y = 16 / INCHES_PER_MM; 
            p.theta = 90 * TICKS_PER_DEGREE; 
        }

        printf("Apply sensor model? [(y) | n]: "); 
        getLine(buffer, IN_BUFFER); 
        if ('n' == buffer[0])
        {
            localize = FALSE; 
        }

        printf("Model motion error? [(y) | n]: "); 
        getLine(buffer, IN_BUFFER); 
        if ('n' == buffer[0])
        {
            modelError = FALSE; 
        }
    }
    
    //if (FAILED(startCrashAvoidance())) { printf("Failed to start crash avoidance\n"); }

    motionInit(p.x ? &p : 0, localize, modelError, f); 

    //gInteractive = 1; 

    //setRaw(0, &old);

    while (!done)
    {
        update = TRUE; 

        c = getc(stdin);
        switch (c)
        {
        case KEY_FWD:            
            mvmt = MOVE_FWD; 
            break; 
        case KEY_BWD: 
            mvmt = MOVE_BACK;
            break; 
        case KEY_RGT:
            mvmt = TURN_RIGHT; 
            break; 
        case KEY_LFT:
            mvmt = TURN_LEFT;
            break; 
        case KEY_SPD_UP:
            if ((speed + SPEED_STEP) > 0x7f)
            {
                speed = 0x7f;
            }
            else { speed += SPEED_STEP; }
            update = FALSE;
            break; 
        case KEY_SPD_DN:
            if ((speed - SPEED_STEP) < 0)
            {
                speed = 0;
            }
            else { speed -= SPEED_STEP; }
            update = FALSE; 
            break; 
        case KEY_ONE_SHOT:
            g_printPDF = ONE_SHOT; 
            break; 
        case KEY_CONTINUOUS:
            g_printPDF = CONTINUOUS; 
            break;
        case KEY_EXIT:
            done = TRUE; 
            break; 
        default:
            update = FALSE; 
            break; 
        }

        if (update && !done)
        {            
            if ((c == KEY_LFT) || (c == KEY_RGT))
            {
                moveT(mvmt, speed + SPEED_STEP * TURN_BONUS, delay);
            }
            else { moveT(mvmt, speed, delay); }

            LogVerbose("[*] move #%d\n", ++count);
        }
    }

    stopCrashAvoidance(); 

    //unsetRaw(0, &old); 
}
/** ****************************************************************************
 * Camera control mode
 */
void camera()
{
    printf("Camera control enabled\n");

    cameraInit(); 
}
/** 
 * The following characters' glyphs represent 2x2 pixel tiles 
 */
BOOL g_highResolution = 0; 

/** ****************************************************************************
 * 
 */
void cam_setDisplayResolution()
{
    RESULT res;
    char buffer[IN_BUFFER];

    printf("High resolution? [(y)es | (n)o]: ");
    res = getLine(buffer, IN_BUFFER);
    if (!FAILED(res))
    {
        g_highResolution = 0; 
        if (buffer[0] == 'y')
        {
            g_highResolution = 1; 
        }
    }
    else { printf("Failed to read input\n"); }
}
/** ****************************************************************************
 * Acquire an image
 */
void cam_getImage()
{
    IMAGE img = {0};
    if (!FAILED(cameraGrabFrame(&img)))
    {
        printf("64 glyph ASCII representation of retrieved image(%d x %d pixels):\n\n", img.x, img.y);

        visionPrintImageAscii(&img, g_highResolution); 
    }
    else { printf("Comms error occurred!\n"); }

    free(img.p); 
}
/** ****************************************************************************
 * 
 */
void cam_writeImage()
{
    RESULT res;
    char buffer[IN_BUFFER];

    printf("File to save frame: ");
    res = getLine(buffer, IN_BUFFER);
    if (!FAILED(res))
    {
        IMAGE img = {0};

        if (!FAILED(cameraGrabFrame(&img)))
        {
            FILE* fp = fopen(buffer, "w"); 
            if (fp)
            {
                printf(" Writing image (%d x %d, %d bytes)\n", img.x, img.y, img.x * img.y * 3); 
                
                fwrite(img.p, 3, img.x * img.y, fp); 

                fclose(fp);
            }
            else { printf("Failed to open file %s\n", buffer); }
        }
        else { printf("Comms error occurred!\n"); } 

        free(img.p);
    }
    else { printf("Invalid input!\n"); }
}
/** ****************************************************************************
 * 
 */
void cam_writeRawImage()
{
    RESULT res;
    char buffer[IN_BUFFER];

    printf("File to save raw frame: ");
    res = getLine(buffer, IN_BUFFER);
    if (!FAILED(res))
    {
        char* img = 0; 
        int size = 0; 

        if (!FAILED(cameraGrabFrameRaw(&img, &size)))
        {
            FILE* fp = fopen(buffer, "w"); 
            if (fp)
            {
                printf(" Writing raw image (%d bytes)\n", size); 
                
                fwrite(img, 1, size, fp); 

                fclose(fp);
            }
            else { printf("Failed to open file %s\n", buffer); }
        }
        else { printf("Comms error occurred!\n"); } 

        free(img);
    }
    else { printf("Invalid input!\n"); }
}
/** ****************************************************************************
 *  
 */
void cam_getHistogram()
{
    RESULT res; 
    char buffer[IN_BUFFER]; 

    printf("Type of histogram to retrieve [r | g | b]: "); 
    res = getLine(buffer, IN_BUFFER); 
    if (!FAILED(res))
    {
        ColorHistogram ch = {0}; 
        int i; 

        res = cameraGetColorHistogram(&ch); 
        if (!FAILED(res))
        {
            if (strchr(buffer, 'r')) 
            { 
                printf("Red:  "); 
                for (i = 0; i < HISTOGRAM_BINS; i++) { printf("%d ", ch.r[i]); }
                printf("\n");                
            }
            if (strchr(buffer, 'g')) 
            { 
                printf("Green:"); 
                for (i = 0; i < HISTOGRAM_BINS; i++) { printf("%d ", ch.g[i]); }
                printf("\n"); 
            }
            if (strchr(buffer, 'b')) 
            { 
                printf("Blue: "); 
                for (i = 0; i < HISTOGRAM_BINS; i++) { printf("%d ", ch.b[i]); }
                printf("\n"); 
            }
        }
        else { printf("Failed to retrieve histogram\n"); }
    }
}
/** ****************************************************************************
 * Make our own histogram from an image retrieved from the camera
 */
void cam_makeHistogram()
{
    RESULT res;
    char buffer[IN_BUFFER];
    IMAGE img = {0};
        
    printf("Display [r | g | b]: "); 
    res = getLine(buffer, IN_BUFFER); 
    if (!FAILED(res))
    {
        if (!FAILED(cameraGrabFrame(&img)))
        {            
            ColorHistogram ch = {0}; 
            
            colorHistogramGenerate(&img, &ch);
            int i;

            if (strchr(buffer, 'r')) 
            { 
                printf("Red:  "); 
                for (i = 0; i < HISTOGRAM_BINS; i++) { printf("%d ", ch.r[i]); }
                printf("\n");                
            }
            if (strchr(buffer, 'g')) 
            { 
                printf("Green:"); 
                for (i = 0; i < HISTOGRAM_BINS; i++) { printf("%d ", ch.g[i]); }
                printf("\n"); 
            }
            if (strchr(buffer, 'b')) 
            { 
                printf("Blue: "); 
                for (i = 0; i < HISTOGRAM_BINS; i++) { printf("%d ", ch.b[i]); }
                printf("\n"); 
            }
        }
        else { printf("Comms error occurred!\n"); }
    }
    
    free(img.p);
}
/** ****************************************************************************
 * Change buffered mode
 */
void cam_setBufferedMode()
{
    RESULT res; 
    char buffer[IN_BUFFER]; 

    printf("Mode [0 | 1]: "); 
    res = getLine(buffer, IN_BUFFER); 
    if (!FAILED(res))
    {
        res = cameraSendCmd(-1, ('0' == buffer[0]) ? "BM 0\r" : "BM 1\r"); 
        if (FAILED(res))
        {
            printf("Failed to set buffered mode\n"); 
        }
    }
    else { printf("Failed to get input line\n"); }
}
/** ****************************************************************************
 * Change buffered mode
 */
void cam_readFrame()
{
    RESULT res; 
    char buffer[IN_BUFFER]; 

    res = cameraSendCmd(-1, "RF\r"); 
    if (FAILED(res))
    {
        printf("Failed to acquire new frame\n"); 
    }
}
/** ****************************************************************************
 * Change buffered mode
 */
void cam_setPixelDifferencingMode()
{
    RESULT res; 
    char buffer[IN_BUFFER]; 

    printf("Mode [0 | 1]: "); 
    res = getLine(buffer, IN_BUFFER); 
    if (!FAILED(res))
    {
        res = cameraSendCmd(-1, ('0' == buffer[0]) ? "PD 0\r" : "PD 1\r"); 
        if (FAILED(res))
        {
            printf("Failed to set pixel differencing mode\n"); 
        }
    }
    else { printf("Failed to get input line\n"); }
}

/** ****************************************************************************
 * Camera shell mode ... 
 */
void cam_shell()
{
    cameraShell(0, 0); 
}
/** ****************************************************************************
 * Vision mode
 */
void vision()
{
    printf("Vision control enabled\n");

    visionInit(); 
}
/** ****************************************************************************
 *
 */
void vision_createCHDatabase()
{
    RESULT res; 
    char buffer[IN_BUFFER]; 

    printf("Image library to create from [%s]: ", DEFAULT_IMAGE_LIBRARY); 
    res = getLine(buffer, IN_BUFFER); 
    if (!FAILED(res))
    {
        ImageLibrary imLibrary; 

        if (buffer[0] != '/') { strcpy(buffer, DEFAULT_IMAGE_LIBRARY); }

        printf(" Opening library @ %s...\n", buffer); 

        if (!FAILED(imageLibraryOpen(buffer, &imLibrary)))
        { 
            printf(" Color histogram library to create [%s]: ", DEFAULT_CH_LIBRARY); 
            res = getLine(buffer, IN_BUFFER); 
            if (!FAILED(res))
            {
                ColorHistogramLibrary chLibrary; 

                if (buffer[0] != '/') { strcpy(buffer, DEFAULT_CH_LIBRARY); }

                printf(" Creating color histogram library at %s...\n", buffer); 
                if (!FAILED(colorHistogramLibraryCreate(buffer, &chLibrary, &imLibrary)))
                {
                    if (FAILED(colorHistogramLibraryWrite(&chLibrary)))
                    {
                        printf(" Failed to write color histogram library\n");
                    } 

                    colorHistogramLibraryDestroy(&chLibrary); 
                }
                else { printf(" Failed to create color histogram library!\n"); }
            }
            else { printf("Failed to get user input\n"); }
        }
        else { printf("Failed to open image library\n"); }
    }
    else { printf("Failed to get user input\n"); }
}
/** ****************************************************************************
 *
 */
void vision_dumpCHDatabase()
{
    RESULT res; 
    char buffer[IN_BUFFER]; 

    printf("Color histogram library to dump [%s]: ", DEFAULT_CH_LIBRARY); 

    res = getLine(buffer, IN_BUFFER); 
    if (!FAILED(res))
    {
        ColorHistogramLibrary chLibrary; 
        ColorHistogramLibraryEntry* entry; 
        int i; 

        if (buffer[0] != '/') { strcpy(buffer, DEFAULT_CH_LIBRARY); }
        
        printf(" Dumping color histogram library at %s...\n", buffer); 
        if (!FAILED(colorHistogramLibraryOpen(buffer, &chLibrary)))
        {
            for (i = 0; i < chLibrary.entries; i++)
            {
                entry = &chLibrary.chList[i]; 

                printf(" Entry %d:\n  %s\n", i + 1, localizationFormatPose(&entry->p));

                colorHistogramPrint(&entry->ch, stdout); 
            }
                
            colorHistogramLibraryDestroy(&chLibrary);
        }
        else { printf(" Failed to create color histogram library!\n"); }
    }
    else { printf("Failed to get user input\n"); }
}
/** ****************************************************************************
 * Get some arbitrary statistics on our library
 */
void vision_statCHDatabase()
{
    RESULT res; 
    char buffer[IN_BUFFER]; 

    printf("Color histogram library to inspect [%s]: ", DEFAULT_CH_LIBRARY); 

    res = getLine(buffer, IN_BUFFER); 
    if (!FAILED(res))
    {
        ColorHistogramLibrary chLibrary; 
        ColorHistogramLibraryEntry* entry; 
        int i; 

        if (buffer[0] != '/') { strcpy(buffer, DEFAULT_CH_LIBRARY); }
        
        printf(" Dumping stats for color histogram library at %s...\n", buffer); 
        if (!FAILED(colorHistogramLibraryOpen(buffer, &chLibrary)))
        {
            int j; 
            short min = 0; 
            short max = 0; 
            ColorHistogram minch = {0};
            ColorHistogram maxch = {0};
            ColorHistogram* ch; 
            int rtotal = 0; 
            int gtotal = 0; 
            int btotal = 0; 

            for (j = 0; j < chLibrary.entries; j++)
            {
                ch = &chLibrary.chList[j].ch; 

                for (i = 0; i < HISTOGRAM_BINS; i++) 
                { 
                    if (ch->r[i] < min) { min = ch->r[i]; } 
                    if (ch->r[i] > max) { max = ch->r[i]; } 
                    if (ch->r[i] < minch.r[i]) { minch.r[i] = ch->r[i]; }
                    if (ch->r[i] > maxch.r[i]) { maxch.r[i] = ch->r[i]; }
                    rtotal += ch->r[i]; 

                    if (ch->g[i] < min) { min = ch->g[i]; } 
                    if (ch->g[i] > max) { max = ch->g[i]; } 
                    if (ch->g[i] < minch.g[i]) { minch.g[i] = ch->g[i]; }
                    if (ch->g[i] > maxch.g[i]) { maxch.g[i] = ch->g[i]; }
                    gtotal += ch->g[i]; 

                    if (ch->b[i] < min) { min = ch->b[i]; } 
                    if (ch->b[i] > max) { max = ch->b[i]; } 
                    if (ch->b[i] < minch.b[i]) { minch.b[i] = ch->b[i]; }
                    if (ch->b[i] > maxch.b[i]) { maxch.b[i] = ch->b[i]; }
                    btotal += ch->b[i]; 
                }
            }

            printf(" Low value:   %d\n", min); 
            printf(" High value:  %d\n", max); 
            printf(" \nLowest values by bin:\n"); 
            colorHistogramPrint(&minch, stdout); 
            printf(" \nHighest values by bin:\n"); 
            colorHistogramPrint(&maxch, stdout); 
            printf(" \nNaive compare of lowest/highest: %f\n", 
                   colorHistogramNaiveCompare(&minch, &maxch));
            printf(" \nAvg R value: %d\n", rtotal / (HISTOGRAM_BINS * chLibrary.entries)); 
            printf(" \nAvg G value: %d\n", gtotal / (HISTOGRAM_BINS * chLibrary.entries)); 
            printf(" \nAvg B value: %d\n", btotal / (HISTOGRAM_BINS * chLibrary.entries)); 
            
            colorHistogramLibraryDestroy(&chLibrary);
        }
        else { printf(" Failed to create color histogram library!\n"); }
    }
    else { printf("Failed to get user input\n"); }
}
/** ****************************************************************************
 * 
 */
void vision_getSmooth()
{
    IMAGE img, imgS; 

    printf("Retrieving image... \n"); 
    if (!FAILED(cameraGrabFrame(&img)))
    {
        printf("Smoothing image... \n"); 

        imgS.x = img.x; 
        imgS.y = img.y; 
        imgS.p = (unsigned char*)malloc(imgS.x * imgS.y * 3); 
        visionSmooth(&img, &imgS); 

        printf("Dumping...\n"); 
        visionPrintImageAscii(&imgS, g_highResolution); 
    }
    else { printf("Comms error occurred!\n"); }

    free(imgS.p);
    free(img.p); 
}
/** ****************************************************************************
 * 
 */
void vision_getEdge()
{
    IMAGE img, imgS; 

    printf("Retrieving image... \n"); 
    if (!FAILED(cameraGrabFrame(&img)))
    {
        printf("Detecting edges... \n"); 

        imgS.x = img.x; 
        imgS.y = img.y; 
        imgS.p = (unsigned char*)malloc(imgS.x * imgS.y * 3); 
        visionSmooth(&img, &imgS); 
        visionEdgeDetect(&imgS, &img);

        printf("Dumping...\n"); 
        visionPrintImageAscii(&img, g_highResolution); 
    }
    else { printf("Comms error occurred!\n"); }

    free(imgS.p);
    free(img.p); 
}
/** ****************************************************************************
 * 
 */
void vision_makeNoise()
{
    IMAGE img; 

    printf("Retrieving image... \n"); 
    if (!FAILED(cameraGrabFrame(&img)))
    {
        printf("Generating noise... \n"); 
    
        visionGenerateNoiseFast(&img); 

        printf("Dumping...\n"); 
        visionPrintImageAscii(&img, g_highResolution); 
    }
    else { printf("Comms error occurred!\n"); }

    free(img.p); 
}
/** ****************************************************************************
 * 
 */
void vision_writeSmooth()
{
    RESULT res;
    char buffer[IN_BUFFER];

    printf("File to save image: ");
    res = getLine(buffer, IN_BUFFER);
    if (!FAILED(res))
    {
        IMAGE img = {0};

        if (!FAILED(cameraGrabFrame(&img)))
        {
            IMAGE imgS = {0};

            imgS.x = img.x; 
            imgS.y = img.y; 
            imgS.p = (unsigned char*)malloc(imgS.x * imgS.y * 3); 
            visionSmooth(&img, &imgS);

            FILE* fp = fopen(buffer, "w"); 
            if (fp)
            {
                printf(" Writing image (%d x %d, %d bytes)\n", imgS.x, imgS.y, imgS.x * imgS.y * 3); 
                
                fwrite(imgS.p, 3, imgS.x * imgS.y, fp); 

                fclose(fp);
            }
            else { printf("Failed to open file %s\n", buffer); }

            free(imgS.p);
        }
        else { printf("Comms error occurred!\n"); }

        free(img.p);
    }
    else { printf("Invalid input!\n"); }
}
/** ****************************************************************************
 * 
 */
void vision_writeEdge()
{
    RESULT res;
    char buffer[IN_BUFFER];

    printf("File to save image: ");
    res = getLine(buffer, IN_BUFFER);
    if (!FAILED(res))
    {
        IMAGE img = {0};

        if (!FAILED(cameraGrabFrame(&img)))
        {
            IMAGE imgS = {0};

            imgS.x = img.x; 
            imgS.y = img.y; 
            imgS.p = (unsigned char*)malloc(imgS.x * imgS.y * 3); 
            
            visionSmooth(&img, &imgS); 
            visionEdgeDetect(&imgS, &img);

            FILE* fp = fopen(buffer, "w"); 
            if (fp)
            {
                printf(" Writing image (%d x %d, %d bytes)\n", img.x, img.y, img.x * img.y * 3); 
                
                fwrite(img.p, 3, img.x * img.y, fp); 

                fclose(fp);
            }
            else { printf("Failed to open file %s\n", buffer); }

            free(imgS.p);
        }
        else { printf("Comms error occurred!\n"); }

        free(img.p);
    }
    else { printf("Invalid input!\n"); }
}
/** ****************************************************************************
 * 
 */
void vision_copyImageLibrary()
{
    RESULT res; 
    char buffer[IN_BUFFER];

    printf("Full path to library to copy [default %s]: ", DEFAULT_IMAGE_LIBRARY);
    res = getLine(buffer, IN_BUFFER);
    if (!FAILED(res))
    {
        ImageLibrary library; 

        if (buffer[0] != '/')
        {
            printf("Invalid input, defaulting...\n");
            strcpy(buffer, DEFAULT_IMAGE_LIBRARY); 
        }

        printf(" Opening %s...\n", buffer); 
            
        res = imageLibraryOpen(buffer, &library); 
        if (OK == res) 
        {
            printf("Library to create: "); 
            res = getLine(buffer, IN_BUFFER); 
            if (OK == res) 
            {
                ImageLibrary newLibrary; 
                res = imageLibraryCreate(buffer, &newLibrary); 
                if (OK == res)
                {
                    printf(" Type of library to create : (c)opy, (f)ilter noise, (e)dge detect : "); 
                    res = getLine(buffer, IN_BUFFER); 
                    if (OK == res)
                    {
                        int i; 
                        IMAGE src, dest, temp; 
                        Pose p;
                        
                        dest.x = 87; 
                        dest.y = 143;
                        dest.color = RGB; 
                        dest.p = malloc(87 * 143 * 3); 

                        temp.x = 87; 
                        temp.y = 143; 
                        temp.p = malloc(87 * 143 * 3); 

                        for (i = 1; (res == OK)  && (i <= library.entries); i++) 
                        {
                            res == imageLibraryGetEntry(&library, i, &src, &p);
                            if (res == OK)
                            {
                                switch (buffer[0])
                                {
                                case 'c':
                                case 'C':
                                    memcpy(dest.p, src.p, 87 * 143 * 3); 
                                    break; 
                                case 'f':
                                case 'F':
                                    visionSmooth(&src, &dest); 
                                    break; 
                                case 'e':
                                case 'E':
                                    visionSmooth(&src, &temp);
                                    visionEdgeDetect(&temp, &dest); 
                                    break; 
                                default: 
                                    res = INVALID_ARGUMENT; 
                                    break; 
                                }
                                
                                if (OK == res) 
                                {
                                    res = imageLibraryAddEntry(&newLibrary, &dest, &p);
                                    if (FAILED(res))
                                    {
                                        printf(" Failed to add entry to new library\n");
                                    }
                                }                                
                            }
                            else { printf(" Failed to open entry %d\n", i); }
                            
                            free(src.p); 
                            src.p = 0; 
                        }

                        if (FAILED(imageLibraryWrite(&newLibrary))) 
                        {
                            printf(" Failed to write library %s\n", library.path); 
                        }

                        free(dest.p); 
                        free(temp.p); 
                    }
                    else { printf (" Failed to read user input\n"); }
                }
                else { printf(" Failed to create library %s\n", buffer); }
            }
            else { printf(" Failed to read user input\n"); }
        }   
        else { printf(" Failed to open %s.\n"); }
    }
}
/** ****************************************************************************
 * Encoder debugging
 */
void encoders()
{
    printf("Encoder control enabled\n");
}
/** ****************************************************************************
 * Get the encoder values
 */
void encoder_get()
{
    int32_t pos; 
    RESULT  res;
    int     i;
    
    for (i = 0; motors[i]; i++)
    {
        res = robostixEncoderGetPos(motors[i], &pos); 
        if (!FAILED(res))
        {
            printf("!  enc: %d\n", pos);
        }
        else { printf("Error retrieving encoder value (res = %d)!\n", res); }
    }
}
/** ****************************************************************************
 * Reset the encoder values
 */
void encoder_reset()
{
    RESULT   res;
    int      i;
    
    for (i = 0; motors[i]; i++)
    {
        res = robostixEncoderSetPos(motors[i], 0); 
        if (FAILED(res))
        {
            printf("Error zeroing encoder value (res = %d)!\n", res); 
        }
    }
}

/** ****************************************************************************
 * Motor debugging
 */
void motor()
{
    printf("Motor control enabled\n"); 
}
/** ****************************************************************************
 * Set motor speed    
 */
void motor_setSpeed()
{
    int8_t speed; 
    int    res;
    MOTOR_ID id; 
    
    char buffer[IN_BUFFER];

    printf("Motor bank (l | r): ");
    res = getLine(buffer, IN_BUFFER);
    if (!FAILED(res))
    {
        if (buffer[0] == 'l')     
        { 
            id = LEFT;
        }
        else if (buffer[0] == 'r') 
        { 
            id = RIGHT; 
        }

        printf("Speed (-128-127): "); 
        res = getLine(buffer, IN_BUFFER);
        if (!FAILED(res))
        {            
            speed = atoi(buffer);
        }
    }
    
    if (!FAILED(res))
    {
        printf("Setting motor speed on bank %x to %d\n", id, speed); 
        res = robostixMotorSetSpeed(id, speed); 
        if (FAILED(res))
        {
            printf("Error setting motor speed (res = %d)!\n", res); 
        }
    }
}

/** ****************************************************************************
 * Proximity detector debugging
 */
void proximity()
{
    printf("Proximity sensor control enabled\n"); 
}
/** ****************************************************************************
 * 
 */
void dbg_rand()
{
    int res = 0; 
    char buffer[IN_BUFFER] = {0};
    int i, sd; 
    double n = Normal(0, 1); 
    double f = Random();

    printf("randn: F- %f D- %Lf rF- %f\n", (float)n, n, randN()); 
    printf("randF: F- %f D- %Lf rF- %f\n", (float)f, f, randF()); 
    printf("randI: F- %d rF- %d\n", RandomI(), randI());

    printf("Number of gaussians to generate: "); 
    res = getLine(buffer, IN_BUFFER); 
    if (!FAILED(res))
    {
        i = atoi(buffer); 
        for (i = atoi(buffer); i > 0; i--) { printf("%3d, ", (int)(randN() * 6.0f)); }
        printf("\n"); 
    }
}
/** ****************************************************************************
 * 
 */
void dbg_randTest()
{
    TestRandom(); 
}
/** ****************************************************************************
 * Show prox detect state
 */
void prox_show()
{
    RESULT res; 
    BOOL left, right; 

    res = robostixProxGet(&left, &right); 
    if (!FAILED(res))
    {
        printf("Left [%d] - Right [%d]\n", left, right); 
    }
    else { printf("Failed to retrieve proximity detector state (res = %d)\n", res); }
}
/** ****************************************************************************
 * Robostix control 
 */
void robostix()
{
    printf("Robostix control enabled\n"); 
}
/** ****************************************************************************
 * 
 */
void wander() 
{
    printf("Wanderer control enabled\n"); 
}
/** ****************************************************************************
 * Robostix shell mode ... 
 */
void rs_shell()
{
    robostixShell(0, 0); 
}
/** ****************************************************************************
 * Load a binary (.hex) and program it via the i2c boot-loader (which must've been
 * written via uisp previously)
 */
void rs_load_i2c()
{
    int res = 0; 
    char buffer[IN_BUFFER];

    printf("File to program: ");
    res = getLine(buffer, IN_BUFFER); 
    if (!FAILED(res))
    {
        pid_t pid; 

        pid = fork(); 
        if (0 == pid)
        {            
            printf(" Programming like this:\n /rs/i2c-load --reset 0x0b write %s\n", buffer); 
            execlp("/rs/i2c-load", "i2c-load", "--reset", "0x0b", "write", buffer, (char *)0);
            
            printf("exec error, %d\n", errno); 
            exit(errno); 
        }
        else if (pid > 0) 
        {
            pid = waitpid(pid, &res, 0);
            if (pid < 0)
            {
                printf("waitpid error, %d\n", pid); 
            }
        }
        else { printf("fork error, %d\n", errno); } 
    }
    else { printf("Input buffer size (%d) exceeded!\n", IN_BUFFER); } 

}
/** ****************************************************************************
 * Load a binary (.hex) and write it to EEPROM on the robostix... replacing 
 * previous contents
 */
void rs_load_uisp() 
{
    int res = 0; 
    char buffer[IN_BUFFER];

    strcpy(buffer, UISP_FILE_ARG);

    printf("File to program: ");
    res = getLine(buffer + sizeof(UISP_FILE_ARG) - 1, IN_BUFFER - sizeof(UISP_FILE_ARG) - 1); 
    if (!FAILED(res))
    {
        pid_t pid; 

        pid = fork(); 
        if (0 == pid)
        {            
            printf(" Programming like this:\n /rs/uisp --erase --upload %s\n", buffer); 
            execlp("/rs/uisp", "uisp", "--erase", "--upload", buffer, (char *)0);
            
            printf("exec error, %d\n", errno); 
            exit(errno); 
        }
        else if (pid > 0) 
        {
            pid = waitpid(pid, &res, 0);
            if (pid < 0)
            {
                printf("waitpid error, %d\n", pid); 
            }
        }
        else { printf("fork error, %d\n", errno); } 
    }
    else { printf("Input buffer size (%d) exceeded!\n", IN_BUFFER); } 
}
/** ****************************************************************************
 * Set reset state of the robostix
 */
void rs_reset() 
{
    int res = 0; 
    char buffer[IN_BUFFER] = {0};

    printf("Type of reset? (hard | soft): ");
    res = getLine(buffer, IN_BUFFER); 
    if (!FAILED(res))
    {
        if (0 == strcmp(buffer, "hard")) 
        {
            robostixReset(TRUE); 
        }
        else if (0 == strcmp(buffer, "soft"))
        {
            robostixReset(FALSE); 
        }
        else { printf("Invalid reset type (%s)!\n", buffer); }
    }
    else { printf("Input buffer size (%d) exceeded!\n", IN_BUFFER); } 
}
/** ****************************************************************************
 *
 */
void rs_setLogging()
{
    RESULT res; 
    char buffer[IN_BUFFER] = {0};

    printf("Set logging state (on | off): ");
    res = getLine(buffer, IN_BUFFER); 
    if (!FAILED(res))
    {
        if (0 == strcmp(buffer, "on"))
        {
            robostixSetLogging(1); 
        }
        else if (0 == strcmp(buffer, "off"))
        {
            robostixSetLogging(0); 
        }
    }
}
/** ****************************************************************************
 *
 */
void rs_getLEDs() 
{
    BOOL red, yellow, blue; 

    robostixLEDGet(RED, &red); 
    robostixLEDGet(BLUE, &blue); 
    robostixLEDGet(YELLOW, &yellow); 

    printf("R[%c] B[%c] Y[%c]\n", 
           red ? '*' : ' ', 
           blue ? '*' : ' ', 
           yellow ? '*' : ' ');    
}
/** ****************************************************************************
 *
 */
void rs_toggleLEDs()
{
    BOOL red, yellow, blue; 

    robostixLEDGet(RED, &red); 
    robostixLEDGet(BLUE, &blue); 
    robostixLEDGet(YELLOW, &yellow); 

    printf("R[%c] B[%c] Y[%c]\n  Toggling...\n", 
           red ? '*' : ' ', 
           blue ? '*' : ' ', 
           yellow ? '*' : ' ');    

    robostixLEDSet(RED, !red); 
    robostixLEDSet(BLUE, !blue); 
    robostixLEDSet(YELLOW, !yellow); 
}
/** ****************************************************************************
 *
 */
void wander_start()
{
    startWanderer(TRUE); 
} 
/** ****************************************************************************
 *
 */
void wander_stop()
{
    stopWanderer();
} 
/** ****************************************************************************
 * Debug command handler... don't really need to do anything at the moment.  The
 * child commands do most of the good stuff.  Implement anything that should be 
 * done when we go into debug mode here...
 */
void dbg() 
{
    printf("Debug enabled\n"); 
}
/** ****************************************************************************
 * Toggle the non heartbeat LED...
 */
void dbg_toggleHeartbeat() 
{
    static BOOL state = FALSE; 

    if (state)
    {
        state = FALSE; 
        stopHeartbeat(); 
    }
    else 
    {
        state = TRUE; 
        startHeartbeat(); 
    }
}
/** ****************************************************************************
 * Toggle debug tracing on/off, default is on (?)
 */
void dbg_setLogging()
{
    RESULT res; 
    static char buffer[IN_BUFFER];

    printf("Set logging state (quiet | normal | verbose | debug): ");

    res = getLine(buffer, IN_BUFFER); 
    if (!FAILED(res))
    {
        if (0 == strcmp(buffer, "quiet"))
        {
            gQuiet = 1; 
            gVerbose = 0; 
            gDebug = 0;
        }
        else if (0 == strcmp(buffer, "normal"))
        {
            gQuiet = 0; 
            gVerbose = 0; 
            gDebug = 0; 
        }
        else if (0 == strcmp(buffer, "verbose"))
        {
            gQuiet = 0; 
            gVerbose = 1; 
            gDebug = 0; 
        }
        else if (0 == strcmp(buffer, "debug"))
        {
            gQuiet = 0; 
            gVerbose = 1; 
            gDebug = 1; 
        }
    }
} 
/** ****************************************************************************
 * Test memory available.
 */
void dbg_memTest()
{
    /**@todo make this relevant in gumstix land*/
}
/** ****************************************************************************
 * Invoke debug function 1
 */
void dbg_fn1()
{
}
/** ****************************************************************************
 * Invoke debug function 2
 */
void dbg_fn2()
{
}
/** ****************************************************************************
 * Party 
 */
void party()
{
    printf("Party mode enabled\n"); 
}
/** ****************************************************************************
 * 
 */
void party_dance()
{
    /**@todo implement celebratory behaviors */   
}

/** ****************************************************************************
 * Party 
 */
void party_sing()
{
    /**@todo add speaker and implement :p  */
}

/** ****************************************************************************
 * Halt all behaviors and exit 
 */
void stoop()
{
    /**@todo stop oughtta initiate a graceful shutdown of all behaviors/resources, 
     for stopping the motor controller will keep us from damaging babies and such */
    robostixMotorSetSpeed(LEFT | RIGHT, 0);

    exit(0);
}
/** ****************************************************************************
 * Reboot the robot
 */
void rebooot()
{
    reboot(RB_AUTOBOOT);
}
/**@}*/
