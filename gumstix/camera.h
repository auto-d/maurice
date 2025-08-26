/**
 * @file
 * 
 * @brief Gumstix interface to the Robostix.  Most of these could be abstracted some to hide that the 
 * implementation resides on the robostix.  But things start to get confusing in a hurry with
 * all the different implementations of encoderGetPos and whatnot between RS and GS source trees.
 * This makes things easier for my tired old brain. 
 *
 * @defgroup Camera
 * @ingroup Maurice
 */
#ifndef _CAMERA_H_
#define _CAMERA_H_

#include "common.h"
#include <termios.h>
#include "vision.h"

/**
 * Initialize the camera API
 */
RESULT cameraInit();
/**
 * Grab a frame
 *
 * @param img  the resulting frame, client must deallocate img.p via free() 
 *             in all cases
 *
 * @return OK    - success\n
 *         ERROR - comm failure
 *
 * @todo support client supplied image type (RGB or individual channels) 
 */
RESULT cameraGrabFrame(IMAGE* img); 
/**
 * Grab a frame, return the raw bytes from the camera
 *
 * @param img  ptr to image buffer, client must deallocate
 * @param size number of bytes read
 *
 * @return OK    - success\n
 *         ERROR - comm failure
 *
 * @todo support client supplied image type (RGB or individual channels) 
 */
RESULT cameraGrabFrameRaw(char** img, int* size);
/**
 * Retrieve a histogram
 *
 * @param h the histogram to populate
 * @param c the color to retriev, RED, GREEN, BLUE
 *
 * @return OK      - success\n
 *         ERROR... - comm failure
 */
RESULT cameraGetMonoHistogram(Histogram* h, COLOR c);
/**
 * Retrieve a color (RG & B) histogram
 *
 * @param ch the color histogram to populate
 *
 * @return OK      - success\n
 *         ERROR... - comm failure
 */
RESULT cameraGetColorHistogram(ColorHistogram* ch);
/**
 * Send a command to the camera
 * 
 * @param fd  file descriptor to use to communicate with the camera, if -1 is
 *            provided, the default device will be attempted
 * @param cmd the command string to issue to the camera
 *
 * @return whether or not the command was sent successfully, more specifically:
 *             OK           - ACK was received
 *             ERROR        - NCK  " "
 *             COMMS_ERROR  - transmission failure
 */
RESULT cameraSendCmd(int fd, char* cmd);

/**
 * Connect stdin/stdout of the current process to the camera 
 *
 * @param baud  baud rate for the connection
 * @param port  port to use, e.g. /dev/ttyS0
 * @return success indicator
 */
RESULT cameraShell(speed_t baudRate, const char* portStr);

#endif
