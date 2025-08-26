/**
 * @file
 * 
 * @brief Map stuff
 */
#include "map.h"
#include "rand.h"
#include "vision.h"
#include "motion.h"

/**
 * @addtogroup Mapping
 * @{
 */

/****************************** DATA ********************************************/
int16_t* g_pMap = 0; 
long g_nMapSize = 0; 

/****************************** FORWARD DECLARATIONS ****************************/

/****************************** GLOBAL ******************************************/

/********************************************************************************/
void mappingInit()
{
    randInit(); 

#ifdef WIN32
    int cmX;
    int cmY;
    int rem; 

    /*
     * Figure the map size we need to allocate based on the 16 bits per centi-
     * meter deal...  We simply ensure each dimension is rounded up to the next
     * increment of 4 centimeters, since we allocate in 4x4 pieces (i.e. a 
     * single int that represents 4 cm in the x and 4 cm in the y.
     */
    rem = ENV_BOUND_X_CM % 4;
    cmX = ENV_BOUND_X_CM + (rem ? 4 - rem : 0);

    rem = ENV_BOUND_Y_CM % 4;
    cmY = ENV_BOUND_Y_CM + (rem ? 4 - rem : 0);

    g_nMapSize = (cmX * cmY / 16) * sizeof(int16); 
    g_pMap = malloc(g_nMapSize);
#endif

#ifdef DEBUG
    /*
     * Init the global point that we'll pretend the sensors are driving us 
     * towards...  for debugging MCL
     */
    g_spot.x = rand() % (ENV_BOUND_X_CM * MM_PER_CM); 
    g_spot.y = rand() % (ENV_BOUND_Y_CM * MM_PER_CM); 
    g_spot.theta = rand() % MAX_THETA; 
#endif

}
/******************************************************************************/
void mappingRecordMap()
{
}
/********************************************************************************/
void renderMap()
{
    /*
     * Render a map based on the dimensions we've set up... 
     */
#ifdef WIN32
/** @todo render the map, we currently don't use anything but the bounds here */    
    _render_map(g_pMap, g_nMapSize, ENV_BOUND_X_CM, ENV_BOUND_Y_CM);
#elif defined (LINUX)
#elif defined (KOS)
#endif
}
/********************************************************************************/
void clearMap()
{
#ifdef WIN32
    _clear_map();
#elif defined (LINUX)
#elif defined (KOS)
#endif
}
/********************************************************************************/
void renderPose(Pose* p)
{
    /*
     * Translate to expected units, millimeters to centimeters for the 
     * displacement and ticks to degrees for the rotation.
     */
#ifdef WIN32
    _render_pose(p->x/MM_PER_CM,p->y/MM_PER_CM,p->theta/TICKS_PER_DEGREE);
#elif defined (LINUX)
#elif defined (KOS)
#endif
}
/****************************** LOCAL *******************************************/

/** @} */
