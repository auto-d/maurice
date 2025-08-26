/**
 * @file
 * 
 * @brief Motion APIs.
 *
 * @note All motion calls are synchronous!  If you're concerned with burning
 * time in your task while doing nothing but waiting for the robot to traverse a
 * distance, spawn another task to do it for you!
 *
 * @note At a diameter of 3.5" the tread will travel very close to 11" (10.995574275") 
 * per revolution of the output shaft.  The encoders will yield 480 ticks per
 * revolution of the motor shaft.  At a 50:1 reduction this is 24000 ticks... 
 * which matches up exactly with our empirically determined value.  w00t.
 * The tread travel per tick then is 10.99.../24000 = 0.000458148" ().  We keep track of ticks 
 * in a 32bit int, which will permit us to drive 186.41351 miles in either direction
 * before flipping the counter.
 *
 * Converting to metric we have: 
 *  - travel per wheel revolution: 0.279146m 0.279287586585
 *  - travel per tick:  0.00001164m = 0.01164mm
 * 
 * @note The motor output shaft can run up to 150rpm at full throttle.  So we can expect up 
 * to 150rpm / 60s = 2.5 revolutions per second on any wheel, which is 27.5 ~= 2.3 feet/s.
 * That's fast!  :] 
 * 
 * 
 * @defgroup Motion
 * @ingroup Maurice
 */
#ifndef _MOTION_H_
#define _MOTION_H_

#include <sys/types.h>
#include <inttypes.h>
#include "common.h"
#include "map.h"
#include "../robostix/motor.h"
#include "localize.h"

/**
 * @addtogroup Motion
 * @{
 */

/*
 * Tick constants of the encoders
 */
#define UM_PER_TICK     11.64f
#define MM_PER_TICK     0.01164f
#define M_PER_TICK      0.00001164f
#define INCHES_PER_MM   0.03937f
#define MM_PER_INCH     25.4f
#define INCHES_PER_TICK (MM_PER_TICK * INCHES_PER_MM)
/**
 * Speed increments
 *
 * @todo figure out if this is used anywhere... if so it needs to be revised for 
 * the new platform
 */
#define SPEED_UM_PER_MS 8
/** 
 * Err... self explanatory 
 */
#define UM_PER_MM 1000
#define MM_PER_UM 0.001f

/**
 * Used to describe the uncertainty in the shaft encoders.  Gives one 
 * standard deviation of observed error in units per tick...  (that is, 
 * the mean (0) +/- this amount will get you 68% of the experimental 
 * values).
 */
#define ENCODER_ERROR_STDEV_INCHES (0.64f)
#define ENCODER_ERROR_STDEV_TICKS  (1396.57f)
/**
 * In inches...
 */
#define ENCODER_ERROR_MEAN_INCHES (0.7f)
#define ENCODER_ERROR_MEAN_TICKS (1527.5f)
/**
 * Describes the rotational error in degrees per tick, specifically one
 * standard deviation... used to estimate error when traversing a 
 * straight line... which is considerably less precise than when performing 
 * a turn (which only uses the encoder error to compute)
 */
#define ROTATION_DRIFT_STDEV_DEGREES (2.0f)
#define ROTATION_DRIFT_STDEV_TICKS (20.0f)
//#define ROTATION_DRIFT_STDEV_DEGREES (4.0f)
//#define ROTATION_DRIFT_STDEV_TICKS (40.0f)
/** 
 * Constant empirically determined to account for heading error during rotational 
 * motions.  It's ALWAYS negative due to skid steering losses (hence the name) 
 */
#define ROTATION_HEADING_LOSS (0.73f)
/** 
 * Standard deviation of residual (after accounting for above loss) error (note the
 * mean is close enough to zero to ignore)
 */ 
#define ROTATION_RESIDUAL_STDEV_DEGREES (5.0f)
#define ROTATION_RESIDUAL_STDEV_TICKS (50.0f)
//#define ROTATION_RESIDUAL_STDEV_DEGREES (10.0f)
//#define ROTATION_RESIDUAL_STDEV_TICKS (100.0f)
/**
 * The maximum rotation permitted in a single movement
 * @bug this is crap, ought to have a generic solution to the rotation update
 */
#define MAX_ROTATION_DEGREES 3600
#define MAX_ROTATION_TICKS   36000
/** self explanatory */
#define PI_OVER_360 0.00872664626f
/** self explanatory */
#define PI_OVER_180 0.01745329252f
/** self explanatory */
#define _360_OVER_PI 114.591559f
/** "axle" length... for now it's convenient to pretend we're still a two wheeled job */
#define AXLE_LENGTH_MM 190.5f

/** 
 * Unit of speed for the motors, in micrometers per micosecond 
 *
 * @todo is this used?  if so it needs to be updated (currently set for khepera)
 */
#define SPEED 8

/**
 * Describes the movement types that the API knows about
 */
typedef enum
{
    TURN_LEFT,     /**< Turn left, zero displacement  */
    TURN_RIGHT,    /**< Turn right, zero displacement */
    MOVE_FWD,      /**< Go forward                    */
    MOVE_BACK,     /**< Go backward                   */
    STOP,          /**< Stop                          */ 
    MOVEMENT_COUNT
} MOVEMENT; 

/**
 * Start the motion task... 
 * 
 * @note All movements in the motion API are executed in the context of the
 * motion task.
 */
RESULT startMotion(); 
/**
 * Initialize the motion API and whatnot.  *MUST* be called prior to using these
 * funcs
 *
 * @param initial the initial pose, if known (0 invokes global localization)
 * @param sensorCorrection whether or not to integrate the sensor model
 * @param modelError whether or not to incorporate motion error in the motion model
 * @param f type of feature to use while localizing
 */
void motionInit(Pose* initial, BOOL sensorCorrection, BOOL modelError, FeatureType f); 
/**
 * Pulsed/timed movement.  This can be used with a polling technique to achieve
 * a loose displacement... invoke with an infinite duration, repeatedly check
 * the odometry and call stop when it's about right.
 *
 * @param move     The motion type
 * @param spd      The speed with which to undertake the task in multiples of 
 *                 SPEED
 * @param duration The duration of the movement, in milliseconds.  
 */
RESULT moveT(MOVEMENT mvmt, char spd, unsigned int duration);
/**
 * Motion by distance.  Meant to be highly accurate... consequently no speed
 * adjustments... 
 *
 * @param move     The motion type
 * @param dist     The distance for the robots wheels to travel in millimeters
 *
 * @return OK     Success\r
 *         ERROR  The motion did not complete, like the robot is stuck on 
 *                something
 */
RESULT moveD(MOVEMENT mvmt, int dist);
/**
 * Advanced motion, allow both motor speeds to be set, cannot be used with
 * localization! In fact, use of this function will break the localization code,
 * as we expect all motion is handled in a synchronous fashion.
 *
 * @param spdL  Speed to set the left motor to
 * @param spdR  Speed to set the right motor to
 */
void moveX(char spdL, char spdR);
/**
 * Lock/unlock types of movement
 *
 * @param mvmt  The type of movement to restrict
 * @param lock  TRUE = lock; FALSE = unlock
 */
RESULT motionLock(MOVEMENT mvmt, BOOL lock);
/**
 * Turn a pretty arc, given a pulse (duration).  The two direction arguments may
 * be a little confusing... examples should clarify:\n
 * dir1    dir2     arc\n
 * ------------------------------------------------\n
 * FWD     LEFT     forward and to the left\n
 * BACK    RIGHT    backward and to the right\n
 * LEFT    BACK     backward and to the left\n
 * BACK    BACK     backward - same as calling moveP(BACK)\n
 * RIGHT   RIGHT\n  returns ERROR
 *
 * @param d1 The first direction
 * @param d2 The second direction
 * @param radius The radius of the arc
 * @param distance The distance to traverse
 *
 * @return OK    - Executing
 *         ERROR - invalid arg
 */
RESULT arcP(MOVEMENT d1, MOVEMENT d2, unsigned int radius, unsigned int distance);
/**
 * Turn a pretty arc, given a distance.  See documentation for arcP.
 */
RESULT arcD(MOVEMENT d1, MOVEMENT d2, unsigned int radius, unsigned int distance);
/**
 * Rotate
 *
 * @param degrees The number of degrees to rotate.  Positive rotation is defined
 * as clockwise when viewed from above
 */
RESULT rotate(int degrees); 
/**
 * Make popcorn.
 *
 * @result OK    - Success\n
 *
 * @todo remove, there's no sense in having a separate function for this
 */
RESULT stop();

/**
 * Set a waypoint at the current position.
 */
void setWaypoint();
/**
 * Attempt to return to the previous waypoint.  
 */
void returnWaypoint();

/**
 * Creates an odometer
 */
unsigned char createOdo();
/**
 * Zeroizes an odometer
 * 
 * @param odoNo only odo 0 is supported :p
 */
RESULT zeroOdo(unsigned char odoNo);
/**
 * Retrieves an odometer reading
 */
RESULT getOdo(unsigned char odoNo, int* reading);

/**
 * Model a single pose error, based upon the motion model.  In this
 * implementation, the motion error is Gaussian, both in rotation and
 * translation.  Clearly missing is the actual movement that we're trying to
 * estimate error on... this parameter is implicit... it is the last motion
 * carried out by the motion API.
 *
 * @param p The initial pose as an in-param, and a sample pose as an out-param
 *          that accounts for rotational and translational errors in the 
 *          robot's motion.
 */
void modelMotion(Pose* p);

/** @} */

#endif


