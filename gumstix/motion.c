/**
 * @file
 * 
 * @brief Implementation of motion API
 *
 * @bug there's no synchronization going in this (or any other) API at the moment... 
 * this is will be problematic if we have multiple behaviors (threads) working on 
 * motion, etc...  either add synchronization here or drive everything through an 
 * arbitration behavior
 */
#include <unistd.h> 
#include <math.h>
#include "motion.h"
#include "map.h"
#include "../robostix/shared/Log.h"
#include "localize.h"
#include "rand.h"
#include "robostix.h"
#include "task.h"

/**
 * @addtogroup Motion
 * @{
 */

/****************************** DATA ********************************************/

/** 
 * The last movement, this is used to simplify the motion model application.
 * Since we've implemented the localization in lock step with the motion API, we
 * can take a short cut here when the localization component calls back to get
 * new pose estimates
 */
MOVEMENT mvmtLast; 
/**@todo remove... these next two don't need to be global, eh? */
/** The last position measured on the left encoder */
int  lLastPos = 0; 
/** The last position measured on the right encoder */
int  rLastPos = 0;
/** The last distance travelled on the left encoder in ticks */
int   lLastDist = 0;
/** The last distance travelled on the right encoder in ticks*/
int   rLastDist = 0;
/** Square root of two */
#define SQRT2 = 1.414213562;
/** The period to use when polling for movement completion in milliseconds */
#define MOTION_POLL_PERIOD 20
/** The number of poll periods with no motion before a stall is triggered */
#define MOTION_STALL_MAX 2
/** Count of milliseconds where motion is uinterruptible */
static const int MOVEMENT_ATOM = 50; 

#define US_PER_MS 1000

/** */
static BOOL g_locks[MOVEMENT_COUNT] = { FALSE }; 

/* **/
static char* g_mvmt2Str[MOVEMENT_COUNT] =
{
    "TURN LEFT",
    "TURN RIGHT",
    "MOVE FWD",
    "MOVE BACK",
    "STOP"
};

BOOL gModelError = TRUE; 

int gOdometer = 0; 

/****************************** FORWARD DECLARATIONS ****************************/
void move(MOVEMENT cmd, char speed);

/****************************** GLOBAL ******************************************/

/********************************************************************************/
void motionInit(Pose* initial, BOOL sensorCorrection, BOOL modelError, FeatureType f) 
{
    Log("Initializing motion...\n");

    gModelError = modelError; 
    Log(" Error modeling is %s\n", gModelError ? "enabled" : "disabled");

    localizationInit(initial, sensorCorrection, f); 
    randInit(); 
}
/********************************************************************************/
RESULT moveT(MOVEMENT mvmt, char spd, unsigned int duration)
{
    RESULT res = OK; 
    char speedL, speedR;

    if (!g_locks[mvmt]) 
    {
        /*
         * Set the speeds for each motor bank...
         */
        speedL = 0; 
        speedR = 0; 

        switch (mvmt)
        {
        case MOVE_FWD: 
            speedL = spd;
            speedR = spd;
            break; 
        case MOVE_BACK: 
            speedL = -spd;
            speedR = -spd;
            break; 
        case TURN_RIGHT:
            speedL = spd/2;
            speedR = -spd/2;
            break; 
        case TURN_LEFT:
            speedL = -spd/2;
            speedR = spd/2;
            break; 
        case STOP:
            break; 
        default:
            res = INVALID_ARGUMENT; 
            LogError("Unknown command received!\r\n");
            break; 
        }
        
        if (!FAILED(res))
        {
            int lPos; 
            int rPos; 

            /*
             * Track ticks traveled on each encoder... 
             */
            res = robostixEncoderGetPos(LEFT, &lPos);
            if (!FAILED(res))
            {
                res = robostixEncoderGetPos(RIGHT, &rPos);             
                if (!FAILED(res))
                {
                    LogVerbose("-----------------------------------------------------------------\n");
                    LogVerbose("[*] %s for %d ms @ speed %d\n", (int)g_mvmt2Str[mvmt], duration, spd); 

                    res = robostixMotorSetSpeed(LEFT, speedL);
                    if (!FAILED(res))
                    {
                        res = robostixMotorSetSpeed(RIGHT, speedR);
                        if (!FAILED(res))
                        {

                            /*
                             * This movement locking implementation is sorry, ought to replace this
                             * with a more proper form of motion arbitration.
                             */
                            while (duration && !g_locks[mvmt])
                            {
                                if (duration > MOVEMENT_ATOM)
                                { 
                                    usleep(MOVEMENT_ATOM * US_PER_MS); 
                                    duration -= MOVEMENT_ATOM;
                                }
                                else 
                                { 
                                    usleep(duration); 
                                    duration -= duration; 
                                }
                            }
                            
                            stop(); 

                            res = robostixEncoderGetPos(LEFT, &lLastPos);
                            if (!FAILED(res))
                            {
                                res = robostixEncoderGetPos(RIGHT, &rLastPos);             
                                if (!FAILED(res))
                                {
                                    /*
                                     * Save state and invoke the localizer to track this motion
                                     */
                                    lLastDist = lLastPos - lPos;
                                    rLastDist = rLastPos - rPos;
                                    mvmtLast = mvmt;

                                    gOdometer += (lLastDist + rLastDist) / 2;

                                    LogVerbose(" Measured: %dL (%.2f\") %dR (%.2f\") - %d (%.2f) trip total\n", 
                                               lLastDist, lLastDist * INCHES_PER_TICK, 
                                               rLastDist, rLastDist * INCHES_PER_TICK,
                                               gOdometer, gOdometer * INCHES_PER_TICK); 

                                    CHKTIME(localize());       
                                }
                                else { LogError("Failed to get encoder position, error is %d", res); }
                            }
                            else { LogError("Failed to get encoder position, error is %d", res); }
                        }
                        else { LogError("Failed to set motor speed, error is %d", res); }
                    }
                    else { LogError("Failed to set motor speed, error is %d", res); }
                }
                else { LogError("Failed to get encoder position, error is %d", res); }
            }
            else { LogError("Failed to get encoder position, error is %d", res); }
        }
    }
    else { res = LOCKED; }

    return res;
}
/********************************************************************************/
RESULT moveD(MOVEMENT mvmt, int dist)
{
    RESULT res; 

    if (!g_locks[mvmt])
    {
        BOOL there;    
        BOOL stalled; 
        unsigned char stallCount;
        int rTicks;
        int lTicks;
        int lPos;
        int rPos;
        int lNewPos;
        int rNewPos;
    
        there = FALSE; 
        stalled = FALSE; 
        stallCount = 0; 

        /*
         * Calculate the number of ticks to accomplish the move, same for both
         * motors, as we don't allow anything else (too much work to calculate
         * distances).  Then adjust based on the movement type.
         */
        lTicks = rTicks = (dist * UM_PER_MM) / UM_PER_TICK;

        switch (mvmt)
        {
        case MOVE_FWD:
            break; 
        case MOVE_BACK:
            lTicks = -lTicks;
            rTicks = -rTicks;
            break; 
        case TURN_RIGHT:
            rTicks = -rTicks;
            break; 
        case TURN_LEFT:
            lTicks = -lTicks; 
            break; 
        case STOP:
            lTicks = rTicks = 0; 
            break; 
        default:
            LogError("Unknown motion type!\r\n");
            break; 
        }

        //semTake(MOTION, INFINITE);

        /*
         * Track ticks travelled on each encoder... Note these are being assigned to
         * ints, not unsigned ints... so there's potential for them to rollover, I assume we
         * won't encounter that.  Someone else may want to fix if this code lives
         * on.
         */
        //lLastDist = mot_get_position(LEFT_MOTOR);
        //rLastDist = mot_get_position(RIGHT_MOTOR);

        /*
         * Give the xLastPos an initial value for the stall comparison, and in case
         * we somehow don't get into the loop (used elsewhere for motion model) and
         * initialize the xNewPos (holds the motor position we're trying to reach)
         */
        //lLastPos = lNewPos = mot_get_position(LEFT_MOTOR);
        //rLastPos = rNewPos = mot_get_position(RIGHT_MOTOR);

        /* 
         * Add to the current encoder reading the new number of ticks to
         * advance... and command motors to index to new positions.
         */
        lNewPos += lTicks;
        rNewPos += rTicks;

        //mot_new_position_2m(rNewPos, lNewPos);
    
        /* 
         * The above mot_ call is asynchronous, so to ensure no one else tries to
         * move us... nap, wake, check position, repeat...  if no progress, we've
         * likely either undershot the counter or banged into something, either way,
         * quit trying. 
         */
        while (!there && !stalled)
        {
            //tim_suspend_task(MOTION_POLL_PERIOD);

            //lPos = mot_get_position(LEFT_MOTOR);
            //rPos = mot_get_position(RIGHT_MOTOR);
        
            if ((lNewPos <= lPos) && (rNewPos <= rPos))
            {
                there = TRUE;
                //mot_new_speed_2m(0,0);
            }
            /**@bug this is broken for backward motion! due to this conditional, fix!*/ 
            else if ((lLastPos == lPos) || (rLastPos == rPos))
            {
                if (stallCount++ > MOTION_STALL_MAX) 
                { 
                    stalled = TRUE; 
                    //mot_new_speed_2m(0,0);
                }
            }
        
            /*
             * Cache the current position in the xLastPos globals for later use...
             * We update them in the loop as they serve double duty when checking if
             * we've stalled (above).
             */
            //lLastPos = mot_get_position(LEFT_MOTOR);
            //rLastPos = mot_get_position(RIGHT_MOTOR);
        }


        /*
         * Track ticks travelled on each encoder...
         */
        //lLastDist = mot_get_position(LEFT_MOTOR) - lLastDist;
        //rLastDist = mot_get_position(RIGHT_MOTOR) - rLastDist;

        /*
         * Track this movement
         */  
        //localize(); 
        
        res = there ? OK : ERROR;
    }
    else { res = LOCKED; }    

    //semGive(MOTION);

    return res;  
}
/********************************************************************************/
void moveX(char spdL, char spdR)
{
    //semTake(MOTION, INFINITE); 

    //mot_new_speed_2m(spdL, spdR);

    //semGive(MOTION); 
}
/********************************************************************************/
RESULT motionLock(MOVEMENT mvmt, BOOL lock)
{
    RESULT res;

    if (mvmt < MOVEMENT_COUNT)  
    {
        /*
         * If this lock state isn't already set, update it...
         */
        if (g_locks[mvmt] != lock)
        {
            g_locks[mvmt] = lock;

            res = OK; 
        }
        else { res = PARTIAL_SUCCESS; }
    }
    else { res = INVALID_ARGUMENT; }

    return res; 
}
/********************************************************************************/
RESULT arcP(MOVEMENT d1, MOVEMENT d2, unsigned int radius, unsigned int distance)
{
    //semTake(MOTION, INFINITE); 
    //semGive(MOTION);

    /**
     * @todo implement? This would seem to make a lot of calculations more
     * complex throughout the whole API... can't really see a need for it.
     */
    return NOT_IMPL;
}

/********************************************************************************/
RESULT arcD(MOVEMENT d1, MOVEMENT d2, unsigned int radius, unsigned int distance)
{
    //semTake(MOTION, INFINITE); 
    //semGive(MOTION);

    /**
     * @todo implement? This would seem to make a lot of calculations more
     * complex throughout the whole API... can't really see a need for it.
     */
    return NOT_IMPL;
}
/********************************************************************************/
RESULT rotate(int degrees)
{
    //semTake(MOTION, INFINITE); 
    /** 
     * @todo implement ...  just call the moveD after calculating the right
     * number of ticks
     */
    //semGive(MOTION);

    return NOT_IMPL; 
}
/********************************************************************************/
RESULT stop()
{
    robostixMotorSetSpeed(LEFT, 0); 
    robostixMotorSetSpeed(RIGHT, 0);

    return OK; 
}

/********************************************************************************/
void setWaypoint()
{
    //semTake(MOTION, INFINITE); 
    /* Initialize a linked list that will grow every time a command is issued */ 
    /**@todo implement*/ 
    //semGive(MOTION);
}

/********************************************************************************/
void returnWaypoint()
{
    //semTake(MOTION, INFINITE); 
    /**@todo implement*/ 
    /* Issue the commands that have been recorded in reverse order */ 
    //semGive(MOTION);
}
/********************************************************************************/
unsigned char createOdo()
{
    //semTake(MOTION, INFINITE); 
    /**@todo implement*/ 
    //semGive(MOTION);

    return NOT_IMPL; 
}

/********************************************************************************/
RESULT zeroOdo(unsigned char odoNo)
{
    gOdometer = 0; 

    return OK; 
}

/*******************************************************************************/
RESULT getOdo(unsigned char odoNo, int* reading)
{
    if (reading) { *reading = gOdometer; }

    return NOT_IMPL; 
}


/****************************** LOCAL *******************************************/

/**
 * Generate a new pose based on the given pose and the last motion
 * executed... injecting Gaussian error into the encoder motions.
 *
 * @param p The pose to start from...
 */
void modelMotion(Pose* p)
{
    static int estDist;
    static int lEstDist; 
    static int rEstDist; 
    static float radians; 
    static float err; 
    static int ticks; 

    LogDebug("  Modeling: %s\n", localizationFormatPose(p));

    /**@bug we're only seeing the encoders report ~85% of actual distance traversed
       for straight line motion.  erk.  a complicating factor is what appears to be 
       a sluggish motor on the front left, it tends to travel between 10-20% less 
       than its peers for an identical pulse.  the issue with encoder polling on the
       GS amplifies this as we were only reading the front encoders... switched to the
       rear in the hopes of getting better readings for now .*/

    /*
     * Apply an estimation of the robot kinematics here to arrive at a
     * reasonable sample of a new pose.  Our estimate of the error is rather
     * crude... but that's really the whole idea.  The Gaussian error is
     * integrated into the encoders first, regardless of the motion type...
     * allowing us to then update the heading and x,y coordinates.  Note there's
     * nothing fancy going on with the heading... we just assume the more motion
     * in the encoders, the farther off we may be.
     */    
    lEstDist = lLastDist; 
    rEstDist = rLastDist;

    switch (mvmtLast)
    {
    case MOVE_FWD:
    case MOVE_BACK:
        /*
         * Attempt to estimate the net actual distance the robot has traversed
         * by averaging the error corrected encoder distances...
         *
         * Based on the distance traversed, guess the max rotational error by
         * multiplying a normal random variate by the error per unit distance.
         * Oh, and multiply by TICKS_PER_DEGREE to achieve the angle ticks in
         * tenths of a degree, since that's what we actually store.
         * 
         * Note the use of the error constant, which takes the place of
         * fancy kinematics calculations that might yield bearing changes while
         * the robot moves (as well as estimating the error)... 
         */
        estDist = (int) ((lEstDist + rEstDist) / 2);        

        if (gModelError) 
        {
            estDist += (int)(randN() * ENCODER_ERROR_STDEV_TICKS + ENCODER_ERROR_MEAN_TICKS);

            ticks = (int)(ROTATION_DRIFT_STDEV_TICKS * randN());

            p->theta += (ticks > 0) ? ticks : (MAX_ROTATION_TICKS + ticks);
            p->theta %= 3600;
        }

        /*
         * Apply the rotational error to the distance to yield new x/y
         * displacements in mm.  Our coordinate system is upside down in the y
         * (0,0 is upper left ... not lower left of the grid) so flip the y value
         * that cos(theta) kicks out. 
         */
        radians = ((float)p->theta / TICKS_PER_DEGREE) * PI_OVER_180;
        p->x += (int)((float)estDist * sin(radians) * MM_PER_TICK);
        p->y += (int)((float)estDist * cos(radians) * MM_PER_TICK) * -1; 

        if (p->x > ENV_BOUND_X_MM) { p->x = -1; }
        if (p->y > ENV_BOUND_Y_MM) { p->y = -1; }
        break;
    case TURN_RIGHT:
    case TURN_LEFT:
        /*
         * Attempt to estimate the net actual distance the robot has traversed
         * by averaging the error corrected encoder distances... we cheat a little
         * and prep the estimated distance for the theta adjustment. i.e. turns
         * to the right (negative R) = positive rotation
         */
        estDist = (int) ((lLastDist + (-1 * rLastDist)) / 2);

        /*
         * Calculate the proper rotation based on the error 'corrected' encoder
         * distances...  we simplify by taking the total distance traversed and
         * using that to guess the angle... fairly naive, especially if one of
         * the wheels didn't turn due to an obstacle.  Hey, whatever... this is 
         * all about uncertainty.  :p 
         * 
         * Anyway, convert the encoder value into an arc length in millimeters,
         * (since the axle length is in millimeters)... then convert from the
         * arc to angle that sweeps it...  for degrees equation is angle =
         * (arc*360) / (pi*d) where d is the axle length... for radians (not
         * used here) it's just angle = arc/pi.
         */
        ticks = ((estDist * MM_PER_TICK) / AXLE_LENGTH_MM) * _360_OVER_PI * TICKS_PER_DEGREE;

        /*
         * Incorporate the linear skid loss and the normally distributed angular error
         */
        if (gModelError)
        {
            ticks *= ROTATION_HEADING_LOSS; 
            ticks += randN() * ROTATION_RESIDUAL_STDEV_TICKS;
        }

        p->theta += (ticks > 0) ? ticks : (MAX_ROTATION_TICKS + ticks);
        p->theta %= 3600; 

        break;
    case STOP:
    default:
        break;
    }          

    LogDebug("  Yielded:  %s\n", localizationFormatPose(p));
}

/** @} */
