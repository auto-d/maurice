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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/unistd.h>
#include <pthread.h>
#include <getopt.h>
#include <termios.h>
#include "common.h"
#include "camera.h"
#include "../robostix/shared/Log.h"
#include "vision.h"

/**
 * @addtogroup Camera 
 * @{
 */


/** Shell punt character */
const char CAM_EXIT_CHAR = '<'; 

const char* DEFAULT_DEVICE = "/dev/ttyS0";
const int  DEFAULT_BAUD = B115200;

#define ACK_STRING    "ACK\r"
#define NCK_STRING    "NCK\r"
#define ACK_SIZE      (4)
#define PROMPT_CHAR   ':'

/**@todo integrate into task API */
void *cameraReaderThread(void *param);

static BOOL g_initialized = FALSE;

/***************************************************************************/
RESULT cameraInit()
{
    RESULT res = COMMS_ERROR; 
    int fd; 

    if (!g_initialized)
    {
        Log("Initializing CMUCam...\n");

        fd = open(DEFAULT_DEVICE, O_RDWR | O_EXCL);
        if (fd >= 0)
        {
            struct termios attr = {0};

            /*
             * Setup the serial port appropriately
             */
            if (tcgetattr(fd, &attr) >= 0)
            {
                cfmakeraw(&attr);
                
                cfsetispeed(&attr, DEFAULT_BAUD);
                cfsetospeed(&attr, DEFAULT_BAUD);
                
                if (tcsetattr(fd, TCSAFLUSH, &attr) >= 0)
                {
                    res = OK; 
                    g_initialized = TRUE; 
                }
                else { LogError("Unable to update terminal settings: %s\n", (int)strerror(errno)); }
            }
            else { LogError("Unable to retrieve terminal settings: %s\n", (int)strerror(errno)); }        
            
            /*
             * Configure the CMUCam...
             *  - poll mode
             *  - no frame streaming
             *  - histogram bins = 28 (max)
             *  - no histogram tracking
             *  - 16 bits worth of histogram counts
             * 
             * All but the output mask (OM) are supposed to be the 
             * default settings.  But it doesn't always seem to be the case. 
             */
            cameraSendCmd(fd, "\r\r\r"); 
            if (FAILED(cameraSendCmd(fd, "FS 0\r")))   { LogError("Failed to disable frame streaming\n"); } 
            if (FAILED(cameraSendCmd(fd, "PM 1\r")))   { LogError("Failed to enable poll mode\n"); }
            if (FAILED(cameraSendCmd(fd, "HC 0 0\r"))) { LogError("Failed to configure histogram settings\n"); }
            if (FAILED(cameraSendCmd(fd, "HT 0\r")))   { LogError("Failed to disable histogram tracking\n"); }
#define OUTPUT_MASK_STUFF_WORKS
#if defined OUTPUT_MASK_STUFF_WORKS
            /*
             * This doesn't seem to work ... or I'm not understanding how it's supposed to work... 
             * Never receive counts above 255
             */
            if (FAILED(cameraSendCmd(fd, "OM 4 1\r"))) { LogError("Failed to enable 16bit histogram counts\n"); }
#else
            if (FAILED(cameraSendCmd(fd, "OM 4 0\r"))) { LogError("Failed to set output mask\n"); }
#endif
            
            close(fd);
        }
        else { LogError("Failed to open port %s for camera shell\n", (int)DEFAULT_DEVICE); }     
    }
    else { res = PARTIAL_SUCCESS; }

    return res; 
}
/***************************************************************************/
RESULT cameraSendCmd(int fd, char* cmd)
{
    RESULT res = COMMS_ERROR;
    BOOL fdLocal = FALSE; 

    if (fd < 0)
    {
        fd = open(DEFAULT_DEVICE, O_RDWR | O_EXCL);
        fdLocal = TRUE;
    }

    if (fd >= 0)
    {
        /*
         * Write the command to the device and have a look at the first 
         * character returned, it may be a lingering prompt character.  If 
         * so, gobble that prior to looking for the ACK/NCK.
         */
        unsigned cmdSize;
        int      writeSize; 
        char     buffer[ACK_SIZE + 1] = {0};
        LogDebug(" >Issuing %s\n", (int)cmd); 

        cmdSize = strlen(cmd);
        writeSize = write(fd, cmd, cmdSize);
        if (writeSize == cmdSize)
        {            
            read(fd, buffer, 1);
            if (buffer[0] == PROMPT_CHAR)
            {
                read(fd, buffer, ACK_SIZE); 
            }
            else { read(fd, buffer + 1, ACK_SIZE - 1); }

            //LogVerbose("Read response %.2x%.2x%.2x%.2x, comparing..\n", buffer[0], buffer[1], buffer[2], buffer[3]); 
            if (0 == strcmp(buffer, ACK_STRING))
            {
                res = OK; 
            }
            else if (0 == strcmp(buffer, NCK_STRING))
            {
                res = ERROR; 
            }
            else 
            { 
                LogError("Unexpected response received\n"); 
                /**@todo put the bytes back?*/
            }
        }
        else { LogError("Failed to write <%s> to %s (write returned %d)\n", (int)cmd, (int)DEFAULT_DEVICE, (int)writeSize); }

        if (fdLocal) { close(fd); }
    }
    else { LogError("Invalid port provided!\n"); }

    return res; 
}
/***************************************************************************/
RESULT cameraGrabFrame(IMAGE* img)
{ 
    RESULT res = COMMS_ERROR;
    int fd;

    fd = open(DEFAULT_DEVICE, O_RDWR | O_EXCL);
    if (fd > 0)
    {
        /*
         * Request a frame grab from the CMUCam and parse the response:
         * The manual sez SF returns a type F packet (after normal
         * ACK\r): 
         *
         * Type F data packet format flags:
         *  1 - new frame followed by X size and Y size
         *  2 - new col
         *  3 - end of frame
         * 
         *  RGB (CrYCb) ranges from 16-240
         *    1 xSize ySize 2 r g b r g b ... r g b r g b 2 r g b r g b ... r g b r g b 3
         *
         * It's important to note here that I actually mounted the camera upside down
         * due to the location of the lens on the board.  This results in the pixels 
         * being mirrored... so we need to fix.  Write the first pixel we receive
         * to the last pixel location in the buffer.  So 1,1 gets stored in 86,142 for
         * the standard 87x143 pixel images.  
         */
        if (!FAILED(cameraSendCmd(fd, "SF\r")))
        {
            char byte = 0; 
            unsigned int x = 0;
            unsigned int y = 0; 
            int size  = 0;
            BOOL done = FALSE; 

            img->p = 0; 

            while (!done)
            {
                if (1 == read(fd, &byte, 1))
                {
                    switch(byte) 
                    {
                        /**/
                    case 1:
                        if (!img->p)
                        {
                            if (1 == read(fd, &img->x, 1))
                            {                                
                                LogDebug(" Read x dim: %d\n", img->x); 
                                x = img->x * 3 - 1; 
                                
                                if (1 == read(fd, &img->y, 1))
                                {
                                    LogDebug(" Read y dim: %d\n", img->y);
                                    y = img->y - 1;
                                    
                                    size = img->x * img->y * 3; 
                            
                                    img->color = RGB; 
                                    img->p = (char*)malloc(size);
                                    LogDebug(" Allocated %d bytes for image\n", size);
                                }
                                else 
                                {
                                    LogError("Failed to read y dimension\n");
                                    done = TRUE; 
                                }
                            }
                            else 
                            {
                                LogError("Failed to read x dimension\n");
                                done = TRUE;
                            }
                        }
                        else 
                        { 
                            LogError(" Received multiple new frame characters in a single frame, aborting\n"); 
                            done = TRUE; 
                        }
                        break; 
                        /**/            
                    case 2: 
                        y--;
                        x = img->x * 3 - 1;   
                        // LogVerbose("  new row, storing @ %d[%d]\n", y, x);
                        break; 
                        /**/            
                    case 3:
                        LogDebug(" Finished reading image\n"); 
                        done = TRUE; 
                        if (0 == size)
                        {
                            res = OK; 
                        }
                        else 
                        {
                            LogError(" Missed %d bytes\n", size);
                            res = PARTIAL_SUCCESS;
                        }
                        break; 
                        /**/
                    default:
                        if ((x < img->x * 3) && ((y < img->y)) && size) 
                        { 
                            //LogVerbose("p[%d][%d %d] = %x\n", y, x, 2 - 2 * (x % 3), byte);

                            *(img->p +
                              (y * img->x * 3) + /* address the correct row and  */
                              x-- +              /* the correct column and       */
                              2 - 2 * (x % 3)) = /* retain order of rgb bytes    */
                                byte;

                            size--;
                        }
                        else 
                        {
                            LogError(" Exceeded image dimensions!  Aborting read...\n");
                            /**@todo flush the serial channel?*/

                            done = TRUE; 
                        }
                        break; 
                    }
                }
                else 
                { 
                    LogError("Failed to read byte\n");
                    done = TRUE; 
                }
            }
        }
        else { LogError("Failed to request frame\n"); }

        close(fd);
    }
    else { LogError("Failed to open port %s\n", (int)DEFAULT_DEVICE); }

    return res; 
}
/***************************************************************************/
RESULT cameraGrabFrameRaw(char** img, int* size)
{ 
    RESULT res = COMMS_ERROR;
    int fd;

    fd = open(DEFAULT_DEVICE, O_RDWR | O_EXCL);
    if (fd > 0)
    {
        /*
         * Grab the raw image data returned from the CMUCam. 
         * 
         * Type F data packet format flags:
         *  1 - new frame followed by X size and Y size
         *  2 - new col
         *  3 - end of frame
         * 
         *  RGB (CrYCb) ranges from 16-240
         *    1 xSize ySize 2 r g b r g b ... r g b r g b 2 r g b r g b ... r g b r g b 3
         * 
         */
        if (!FAILED(cameraSendCmd(fd, "SF\r")))
        {
            char byte = 0; 
            int  i    = 0;
            BOOL done = FALSE; 

            *size = 87 * 143 * 3 + 1 + 1 + 1 + 143 + 1;
            *img = (char*)malloc(*size);
            
            for (i = 0; !done && (i < *size); i++)
            {
                if (1 == read(fd, &byte, 1))
                {
                    (*img)[i] = byte;
                    
                    if (byte == 3) 
                    {
                        *size = i + 1;                        
                        res = OK; 
                        done = TRUE; 
                    }
                }
                else 
                { 
                    LogError("Failed to read byte\n");
                    done = TRUE; 
                }
            }
        }
        else { LogError("Failed to request frame\n"); }

        close(fd);
    }
    else { LogError("Failed to open port %s\n", (int)DEFAULT_DEVICE); }

    return res; 
}
/***************************************************************************/
RESULT cameraReadAsciiNumber(int fd, unsigned short* data)
{
    RESULT res = COMMS_ERROR;
    char one,two,three,four;
    
    *data = 0; 

    if (1 == read(fd, &one, 1))    
    {
        //printf("read: %x", one); 

        if (one == ' ')
        {
            read(fd, &one, 1);
            //printf(" %x", one);
        }
        
        if (one != ' ' && (1 == read(fd, &two, 1)))    
        {
            //printf(" %x", two);

            if (two == ' ' || two == '\r')
            {
                *data = one - '0';
                res = OK; 
            }
            else 
            {
                if (1 == read(fd, &three, 1))    
                {
                    //printf(" %x", three);
                    
                    if (three == ' ' || three == '\r')
                    {
                        *data = (one - '0') * 10 + (two - '0');
                        res = OK; 
                    }
                    else 
                    {
                        if (1 == read(fd, &four, 1))    
                        {
                            //printf(" %x", four);

                            *data = (one - '0') * 100 + (two - '0') * 10 + (three - '0'); 
                            res = OK; 
                        }
                    }
                }
            }
        }
    }

    //printf("\n >interpreted [%d]\n", *data); 

    return res; 
}
/***************************************************************************/
RESULT cameraGetMonoHistogram(Histogram* h, COLOR c)
{ 
    RESULT res = COMMS_ERROR;
    int fd;

    fd = open(DEFAULT_DEVICE, O_RDWR | O_EXCL);
    if (fd > 0)
    {        
        const char* cmd = 0;

        switch (c)
        {
        case COLOR_RED:
            cmd = "GH 0\r";
            break; 
        case COLOR_GREEN:
            cmd = "GH 1\r"; 
            break; 
        case COLOR_BLUE:
            cmd = "GH 2\r";
            break;            
        default: 
            LogError("Invalid color supplied!\n");
            res = INVALID_ARGUMENT; 
            break; 
        }

        /*
         * Request a histogram from the CMUCam and parse the response:
         * The manual sez SF returns a type H packet (after normal
         * ACK\r): 
         *
         * Type H packet:
         *  H bin0 bin1 bin2 bin3 . bin26 bin27 \r
         *
         * This is the return packet from calling get histogram (GH). Each bin is
         * an 8 bit value that represents the number of pixels that fell within a set
         * range of values on a user selected channel of the image.
         *  Bin0 . number of pixels between 16 and 23
         *  Bin1 . number of pixels between 24 and 31
         *  .
         *  .
         *  .
         *  Bin27 . number of pixels between 232 and 240
         *
         * Further: 
         *  The value returned in each bin is the number of pixels in that bin divided by
         *  the total number of pixels times 256 and capped at 255.
         *
         * And this is ASCII, though it took me an hour to figure that out... do
         * Here's sample output from the streaming mode (PM 0): 
         *  H 0 0 0 0 1 8 23 39 30 19 8 5 5 6 7 8 9 8 7 7 7 5 4 2 1 1 1 31
         * 
         * ...had to look at this to realize they're sending this packet in ASCII, presumed
         * it was the same as
         * 
         * Note histograms are invariant to image orientation, so there's no need to 
         * account for the upside-down-ness of the camera here. 
         */        
        if (cmd)
        {
            if (!FAILED(cameraSendCmd(fd, (char*)cmd)))
            {
                char byte; 
                int  i; 

                res = OK; 
                
                if ((1 == read(fd, &byte, 1)) && (byte == 'H'))
                {
                    for (i = 0; !FAILED(res) && (i < HISTOGRAM_BINS); i++)
                    {
                        res = cameraReadAsciiNumber(fd, &(*h)[i]);
                    }
                    
                    read(fd, &byte, 1); /* \r */
                }
                else { LogError("Unexpected char in H packet (%#x)\n", byte); }
            }
            else { LogError("Failed to request histogram\n"); }
        }

        close(fd);
    }
    else { LogError("Failed to open port %s\n", (int)DEFAULT_DEVICE); }

    return res; 
}
/***************************************************************************/
RESULT cameraGetColorHistogram(ColorHistogram* h)
{
    RESULT res; 

    /**@todo lock down frame so these are guaranteed to reference same data */
    res = cameraGetMonoHistogram(&h->r, COLOR_RED); 
    if (!FAILED(res)) 
    {
        res = cameraGetMonoHistogram(&h->g, COLOR_GREEN); 
        if (!FAILED(res)) 
        {
            res = cameraGetMonoHistogram(&h->b, COLOR_BLUE); 
        }
    }

    return res; 
}
/***************************************************************************/
RESULT cameraShell(speed_t baud, const char* szPort)
{
    RESULT res = ERROR; 

    int fdPort;

    if (!baud) 
    {
        baud = DEFAULT_BAUD;
        Log("Baud rate not provided, defaulting to %#x\n", DEFAULT_BAUD);
    }

    if (!szPort) 
    { 
        szPort = DEFAULT_DEVICE; 
        Log("No port provided, defaulting to %s\n", (int)szPort);
    }

    /*
     * Open za port
     */
    fdPort = open(szPort, O_RDWR | O_EXCL);
    if (fdPort >= 0)
    {
        struct termios attr = {0};
        struct termios attrStdinOld = {0}; 

        if (tcgetattr(fdPort, &attr) >= 0)
        {
            //cfmakeraw(&attr);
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
                struct termios attrStdin = {0};

                // Put stdin & stdout in unbuffered mode.
                setbuf(stdin, NULL);
                setbuf(stdout, NULL);

                // Put stdin in raw mode (i.e. turn off canonical mode). Canonical mode
                // causes the driver to wait for the RETURN character so that line editing
                // can take place. We also want to turn off ECHO.
                if (tcgetattr(fileno(stdin), &attrStdin) >= 0)
                {
                    memcpy(&attrStdinOld, &attrStdin, sizeof(struct termios));

                    //cfmakeraw(&attrStdin); 
                    attrStdin.c_lflag &= ~(ICANON | ECHO);
                    attrStdin.c_cc[VTIME] = 0;
                    attrStdin.c_cc[VMIN] = 1;

                    if (tcsetattr(fileno(stdin), TCSANOW, &attrStdin) >= 0)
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
         * forward stdin to serial out, until special char rx'd.  On quit, restore
         * the attributes on stdin
         */
        if (!FAILED(res)) 
        {
            pthread_t tid;

            int rc = pthread_create(&tid, NULL, cameraReaderThread, (void*)fdPort);
            if (0 == rc)
            {
                char ch;
                BOOL done = FALSE; 

                for (ch = fgetc(stdin); !done; ch = fgetc(stdin))
                {
                    if (ch == CAM_EXIT_CHAR) 
                    { 
                        done = TRUE;
                        Log("Quitting...\n");
                    }
                    else if (write(fdPort, &ch, 1) != 1)
                    {
                        LogError("Write to serial port failed: %s\n", (int)strerror(errno));
                        done = TRUE; 
                    }
                }
            }
            else { LogError("Error creating reader thread: %s\n", (int)strerror(rc)); }

            tcsetattr(fileno(stdin), TCSANOW, &attrStdinOld);
        }

        /**@todo graceful shutdown of reader threadm, via pthread.h
         constructs? */

        close(fdPort);
    }
    else { LogError("Failed to open port %s for camera shell\n", (int)szPort); }

    return res;
}
/** ************************************************************************
 * Thread which processes the incoming serial data.
 */
void *cameraReaderThread(void *param)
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
