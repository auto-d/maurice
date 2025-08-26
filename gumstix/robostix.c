/****************************************************************************
*
*   Copyright (c) 2006 Dave Hylands     <dhylands@gmail.com>
*
*   This program is free software; you can redistribute it and/or modify
*   it under the terms of the GNU General Public License version 2 as
*   published by the Free Software Foundation.
*
*   Alternatively, this software may be distributed under the terms of BSD
*   license.
*
*   See README and COPYING for more details.
*
****************************************************************************/
/*
 * Derived from work by Dave Hylands illustrating the use of the gumstix 
 * serial port (sertest.c) 
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/unistd.h>
#include <getopt.h>
#include <termios.h>
#include "common.h"

#include "task.h"
#include "common/i2c-io-api.h"
#include "common/i2c-api.h"
#include "i2c-io.h"
#include "i2c-help.h"

#include "robostix.h"
#include "../robostix/shared/Log.h"
#include "../robostix/rs_commands.h"
#include "../robostix/shared/i2c.h"
#include "../robostix/rs_commands.h"
#include "../robostix/encoder.h"

#include "BootLoader-api.h"

/**
 * @addtogroup RobostixComms
 * @{
 *
 * @todo synchronize access to these APIs, only one thread should be
 * on the I2C at a time
 */

struct
{
    speed_t     speed;
    unsigned    baudRate;
} gBaudTable[] =
{
    { B50,          50 },
    { B75,          75 },
    { B110,        110 },
    { B134,        134 },
    { B150,        150 },
    { B200,        200 },
    { B300,        300 },
    { B600,        600 },
    { B1200,      1200 },
    { B1800,      1800 },
    { B2400,      2400 },
    { B4800,      4800 },
    { B9600,      9600 },
    { B19200,    19200 },
    { B38400,    38400 },
    { B57600,    57600 },
    { B115200,  115200 },
    { B230400,  230400 }
};

/** Shell punt character */
const char RS_EXIT_CHAR = '<'; 

/**@todo integrate into task API */
void *robostixReaderThread(void *param);

#define RS_RESET_SNOOZE       200000

/**@todo replace these with #include <avr/io.h> */
#define PORTB                 0x1
#define PORTG                 0x6

#define PROX_DETECT_PIN       0
#define PROX_RIGHT_ENABLE_PIN 1
#define PROX_LEFT_ENABLE_PIN  2
#define LED_RED_PIN           4
#define LED_BLUE_PIN          3
#define LED_YELLOW_PIN        4

#define PIN_MASK(pin) (1 << pin)

static Mutex g_i2cMutex;
static BOOL  g_initialized = FALSE;
static int   g_i2cDev = 0; 

/******************************************************************************/
RESULT robostixInit(void)
{
    RESULT res = COMMS_ERROR; 

    if (!g_initialized)
    {
        Log("Initializing Robostix...\n");

        InitializeMutex(&g_i2cMutex); 
        Lock(&g_i2cMutex); 

        /*
         * All rs api calls use the i2c bus, open the driver first
         */
        i2cOpen(&g_i2cDev);            
        
        if (!FAILED(robostixReset(TRUE))) 
        {
            /*
             * Initialize the GPIO for the pins we'll manipulate directly through the 
             * I2C_IO_xxx funcs (currently just the proximity detectors).  Note SetGPIO 
             * and SetGPIODir AND the bits together for the pin and value down on the
             * robostix to set a bit in the appropriate register.  So we 
             * supply: 
             *   - the pin mask to set the pin (dir = IN, logical 1)
             *   - zero to unset the pin (dir = OUT, logical 0)
             *
             * Take care here to never enable both the right and left supply to the detector, 
             * lest we fry something (see IRPD manual)
             */
            if (I2C_IO_SetGPIO(g_i2cDev, PORTG, PIN_MASK(PROX_DETECT_PIN),       0) &&
                I2C_IO_SetGPIO(g_i2cDev, PORTG, PIN_MASK(PROX_RIGHT_ENABLE_PIN), 0) &&
                I2C_IO_SetGPIO(g_i2cDev, PORTG, PIN_MASK(PROX_LEFT_ENABLE_PIN),  0) &&
                I2C_IO_SetGPIODir(g_i2cDev, PORTG, PIN_MASK(PROX_DETECT_PIN),    0) &&  
                I2C_IO_SetGPIODir(g_i2cDev, PORTG, PIN_MASK(PROX_RIGHT_ENABLE_PIN), PIN_MASK(PROX_RIGHT_ENABLE_PIN)) &&
                I2C_IO_SetGPIODir(g_i2cDev, PORTG, PIN_MASK(PROX_LEFT_ENABLE_PIN),  PIN_MASK(PROX_LEFT_ENABLE_PIN))) 
            {
                res = OK; 
                g_initialized = TRUE; 
            }
            else { LogError("Failed to initialized proximity detector GPIO pins!\n"); }
        }
        else { LogError("Failed to reset robostix!\n"); }

        Unlock(&g_i2cMutex); 
    }
    else 
    { 
        LogVerbose("Ignoring repeat call to robostixInit\n"); 
        res = PARTIAL_SUCCESS; 
    }

    return res; 
}
/******************************************************************************/
RESULT robostixReset(BOOL hard)
{
    RESULT res = COMMS_ERROR; 

    if (g_i2cDev) 
    {
        Log("Resetting robostix (%s)...\n", (int)(hard ? "H" : "S"));
        
        /*
         * Reset the robostix.  The defs for the hard reset are ripped from the 
         * robostix_drv.h header... ought to properly include at some point, eh. 
         */
        if (hard)
        {
            int fd = open("/dev/robostix", O_RDWR);
            if (fd >= 0)
            {
                if (!ioctl(fd, _IO('R', 0x81), 1))
                {
                    usleep(RS_RESET_SNOOZE);
                    
                    if (!ioctl(fd, _IO('R', 0x81), 0)) 
                    {
                        res = OK;                
                    }
                }
                close(fd); 
            }
            else { LogError("Failed to open robostix driver!\n"); }
        }       
        else 
        {
            if (BootLoaderReboot(g_i2cDev)) { res = OK; }
        }

        /*
         * Interrupt the boot delay and force the user program to execute, 
         * this saves us some time, while keeping the boot delay reasonable (in the
         * event things go south and we want to load new code via I2C). 
         */
        if (!FAILED(res))
        {
            BootLoaderInfo_t info = {0};

            usleep(RS_RESET_SNOOZE); 

            if (BootLoaderGetInfo(g_i2cDev, &info) && 
                BootLoaderRunProgram(g_i2cDev))
            {
                usleep(RS_RESET_SNOOZE); 
            }
            else { res = COMMS_ERROR; }
        }
    }
    
    return res; 
}
/******************************************************************************/
RESULT robostixEncoderGetPos(MOTOR_ID id, int32_t* pos)
{
    RESULT res = INVALID_ARGUMENT;    

    if (g_initialized) 
    {
        EncoderGetPos_t cmd; 
        EncoderGetPosResponse_t resp; 
        int64_t sum = 0;
        uint8_t size = 0;
        int i;
        int j = 0; 

        Lock(&g_i2cMutex); 

        /*
         * Get encoder position for every bit supplied and average the result
         */
        res = OK; 
        for (i = 1; (i != MOTOR_INVALID) && !FAILED(res); i <<= 1)
        {    
            cmd.id = i & id; 
            if (cmd.id)
            {
                if (I2cProcessBlock(g_i2cDev, ENCODER_GET_POS, &cmd, sizeof(cmd), &resp, sizeof(resp), &size))
                {
                    res = COMMS_ERROR; 
                }
                //else if (sizeof(resp) != size) { res = COMMS_ERROR; }

                j++;
                sum += resp.pos; 
                //LogVerbose("  read encoder %d: %d\n", cmd.id, resp.pos); 
            }
        }

        Unlock(&g_i2cMutex); 

        if (j) 
        { 
            *pos = (int32_t)(sum / j); 
        }
        else { res = INVALID_ARGUMENT; }

        //LogVerbose("  encoder(s) %x: %d\n", id, *pos); 
    }

    return res; 
}
/********************************************************************************/
RESULT robostixEncoderSetPos(MOTOR_ID id, int32_t pos)
{
    RESULT res = OK;

    if (g_initialized) 
    {
        EncoderSetPos_t cmd; 
        uint8_t size = 0;

        cmd.id = id; 
        cmd.pos = pos; 

        Lock(&g_i2cMutex); 

        if (I2cProcessBlock(g_i2cDev, ENCODER_SET_POS, &cmd, sizeof(cmd), 0, 0, &size))
        {
            res = COMMS_ERROR; 
        }
        else if (0 != size) { res = COMMS_ERROR; }

        Unlock(&g_i2cMutex); 
    }

    return res; 
}
/******************************************************************************/
RESULT robostixMotorSetSpeed(MOTOR_ID id, int8_t speed)
{
    RESULT res = OK;

    if (g_initialized) 
    {
        MotorSetSpeed_t cmd; 
        uint8_t size = 0; 

        cmd.id = id; 
        cmd.speed = speed; 

        Lock(&g_i2cMutex); 

        if (I2cProcessBlock(g_i2cDev, MOTOR_SET_SPEED, &cmd, sizeof(cmd), 0, 0, &size))
        {
            res = COMMS_ERROR; 
        }
        else if (0 != size) { res = COMMS_ERROR; }

        Unlock(&g_i2cMutex); 
    }

    return res; 
}
/******************************************************************************/
RESULT robostixProxPoll(BOOL left, BOOL* value)
{
    RESULT res = COMMS_ERROR; 

    if (g_initialized) 
    {
        uint8_t pinVal; 
        uint8_t pinOn; 
        uint8_t pinOff; 

        pinOn  = left ? PROX_LEFT_ENABLE_PIN  : PROX_RIGHT_ENABLE_PIN;
        pinOff = left ? PROX_RIGHT_ENABLE_PIN : PROX_LEFT_ENABLE_PIN;

        /*
         * Disable, enable, read, disable... hopefully minimizes the chance of ever
         * enabling multiple detectors simultaneously (see IRPD docs).
         *
         * Note we invert the truth value of the pin here, as IRPD produces 5v on 
         * absence of obstacle, 0v on presence.  This makes it more intuitive (to 
         * me anyway).
         */
        Lock(&g_i2cMutex); 

        if (I2C_IO_SetGPIO(g_i2cDev, PORTG, PIN_MASK(pinOff), 0))
        {
            if (I2C_IO_SetGPIO(g_i2cDev, PORTG, PIN_MASK(pinOn), PIN_MASK(pinOn)))
            {
                I2C_IO_GetGPIO(g_i2cDev, PORTG, &pinVal);        
                *value = !(pinVal & PIN_MASK(PROX_DETECT_PIN));
            }

            if (I2C_IO_SetGPIO(g_i2cDev, PORTG, PIN_MASK(pinOn), 0))
            {
                res = OK; 
            }
        }
    
        Unlock(&g_i2cMutex); 
    }

    return res; 
}
/******************************************************************************/
RESULT robostixProxGet(BOOL* left, BOOL* right)
{
    RESULT res; 

    if (g_initialized) 
    {
        res = robostixProxPoll(FALSE, right);
        if (!FAILED(res)) 
        {
            res = robostixProxPoll(TRUE, left); 
        }
    }
    return res; 
}
/***************************************************************************/
RESULT robostixLEDSet(LED_INDEX led, BOOL state)
{
    RESULT res = NOT_INITIALIZED; 
    
    if (g_initialized)
    {
        uint8_t pin; 
        uint8_t port; 

        res = OK; 
        switch (led)
        {
        case RED: 
            pin = LED_RED_PIN; 
            port = PORTG; 
            break;
        case BLUE: 
            pin = LED_BLUE_PIN; 
            port = PORTG; 
            break; 
        case YELLOW: 
            pin = LED_YELLOW_PIN; 
            port = PORTB; 
            break; 
        default: 
            res = INVALID_ARGUMENT; 
            break;    
        }
        
        if (!FAILED(res))
        {
            /*
             * Note low pin (val = 0) indicates LED enabled
             */
            Lock(&g_i2cMutex); 

            if (!I2C_IO_SetGPIO(g_i2cDev, port, PIN_MASK(pin), state ? 0 : PIN_MASK(pin)))
            {
                res = COMMS_ERROR; 
            }

            Unlock(&g_i2cMutex); 
        }
    }
    return res; 
} 
/***************************************************************************/
RESULT robostixLEDGet(LED_INDEX led, BOOL* state)
{
    RESULT res = NOT_INITIALIZED; 
    
    if (g_initialized)
    {
        uint8_t pin;
        uint8_t pinVal; 
        uint8_t port; 

        res = OK; 
        switch (led)
        {
        case RED: 
            pin = LED_RED_PIN; 
            port = PORTG; 
            break;
        case BLUE: 
            pin = LED_BLUE_PIN; 
            port = PORTG; 
            break; 
        case YELLOW: 
            pin = LED_YELLOW_PIN; 
            port = PORTB; 
            break; 
        default: 
            res = INVALID_ARGUMENT; 
            break;    
        }

        if (!FAILED(res))
        {
            /*
             * Invert the pin value to get boolean, as low pin (0) indicates LED enabled
             */
            Lock(&g_i2cMutex); 

            if (I2C_IO_GetGPIO(g_i2cDev, port, &pinVal))
            {
                *state = !(pinVal & PIN_MASK(pin));        
            }
            else { res = COMMS_ERROR; }
            
            Unlock(&g_i2cMutex);
        }
    }
    return res; 
}
/***************************************************************************/
RESULT robostixSetLogging(uint8_t enable)
{
    RESULT res = OK;

    if (g_initialized) 
    {
        uint8_t size = 0; 

        Lock(&g_i2cMutex); 

        if (I2cProcessBlock(g_i2cDev, DEBUG_SET_LOGGING, &enable, sizeof(enable), 0, 0, &size))
        {
            res = COMMS_ERROR; 
        }
        else if (0 != size) { res = COMMS_ERROR; }

        Unlock(&g_i2cMutex);
    }
}
/***************************************************************************/
RESULT robostixShell(speed_t baud, const char* szPort)
{
    RESULT res = ERROR; 

    if (g_initialized) 
    {
        int fdPort;

        if (!baud) 
        {
            baud = B38400; 
            Log("Unknown baud, defaulting to 38400\n");
        }

        if (!szPort) 
        { 
            szPort = "/dev/ttyS2"; 
            Log("No port provided, defaulting to %s\n", (int)szPort);
        }

        /*
         * Open za port
         */
        fdPort = open(szPort, O_RDWR | O_EXCL);
        if (fdPort >= 0)
        {
            struct termios attr = {0};

            if (tcgetattr(fdPort, &attr) >= 0)
            {
                attr.c_iflag = 0;
                attr.c_oflag = 0;
                attr.c_cflag = CLOCAL | CREAD | CS8;
                attr.c_lflag = 0;
                attr.c_cc[VTIME] = 0; // timeout in tenths of a second
                attr.c_cc[VMIN] = 1;  // Only wait for a single char

                cfsetispeed(&attr, baud);
                cfsetospeed(&attr, baud);

                if (tcsetattr(fdPort, TCSAFLUSH, &attr) >= 0)
                {
                    struct termios tio;

                    // Put stdin & stdout in unbuffered mode.
                    setbuf(stdin, NULL);
                    setbuf(stdout, NULL);

                    // Put stdin in raw mode (i.e. turn off canonical mode). Canonical mode
                    // causes the driver to wait for the RETURN character so that line editing
                    // can take place. We also want to turn off ECHO.
                    if (tcgetattr(fileno(stdin), &tio) >= 0)
                    {
                        tio.c_lflag &= ~(ICANON | ECHO);
                        tio.c_cc[VTIME] = 0;
                        tio.c_cc[VMIN] = 1;

                        if (tcsetattr(fileno(stdin), TCSANOW, &tio) >= 0)
                        {
                            res = OK; 
                        }
                        else { LogError("Unable to update terminal settings: %s\n", (int)strerror(errno)); }
                    }
                    else { LogError("Unable to retrieve terminal settings: %s\n", (int)strerror(errno)); }
                }
                else { LogError("Call to tcsetattr failed: %s\n", (int)strerror(errno)); }
            }
            else { LogError("Call to tcgetattr failed: %s\n", (int)strerror(errno)); }

            /*
             * If setup was ok, forward serial input to stdout (via reader thread) and 
             * forward stdin to serial out, until special char rx'd
             */
            if (!FAILED(res)) 
            {
                pthread_t tid;

                int rc = pthread_create(&tid, NULL, robostixReaderThread, (void*)fdPort);
                if (0 == rc)
                {
                    char ch;
                    int  chInt;

                    for (chInt = fgetc(stdin); chInt >= 0; chInt = fgetc(stdin))
                    {
                        ch = (char)chInt;
                     
                        if (ch == RS_EXIT_CHAR) 
                        { 
                            chInt = -1; 
                        }
                        else if (write(fdPort, &ch, 1) != 1)
                        {
                            LogError("Write to serial port failed: %s\n", (int)strerror(errno));
                            chInt = -1; 
                        }
                    }
                }
                else { LogError("Error creating reader thread: %s\n", (int)strerror(rc)); }
            }

            /**@todo graceful shutdown of reader threadm, via pthread.h
               constructs? */

            close(fdPort);
        }
        else { LogError("Failed to open port %s for robostix shell\n", (int)szPort); }
    }

    return res;
}
/** ************************************************************************
 * Thread which processes the incoming serial data.
 */
void *robostixReaderThread(void *param)
{
    char ch;
    int  bytes;
    int  fdPort = (int)param; 

    for (bytes = read(fdPort, &ch, 1); bytes >= 0; bytes = read(fdPort, &ch, 1))
    {
        putc(ch, stdout);
    }
    
    if (bytes < 0) { LogError("Serial port read failed: %s\n", (int)strerror(errno)); }

    return 0;
}
/** @} */
