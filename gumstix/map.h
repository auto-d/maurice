/**
 * @file
 * 
 * @brief Mapping stuff
 *
 * @defgroup Mapping
 * @ingroup Maurice
 */
#ifndef _MAP_H_
#define _MAP_H_

#include "common.h"

/**
 * @addtogroup Mapping
 * @{
 */

/*
 * Room dimensions: 
 *  17' 2" (x) x 13' 4" (y) =
 *  206" x 160" = 
 *  5232.4mm x 4064mm
 *
 * If we populate the database with images every 18" (457mm) in the x and y we'll 
 * end up with somewhere around 500 entries after accounting for occupied positions.  
 * Start 8" (203.2mm) from the walls
 */
#define MAP_DISPLACEMENT_INCREMENT (457) 
#define MAP_ANGLE_INCREMENT        (450)
#define MAP_INITIAL_OFFSET         (203)

/** The max x dimension of the environment */
#define ENV_BOUND_X_MM (5232)
/** The max y dimension of the environment */
#define ENV_BOUND_Y_MM (4064)
/** */
#define MAX_THETA (3600)
/** Err... self explanatory */
#define MM_PER_CM (10)
/**
 * Map of the environment...  Do we need one?  It would be an occupancy grid,
 * essentially.  Tells us what positions are empty (okay for this robot to
 * occupy) and which are not (hence can be matched to obstacles encountered,
 * used to determine visibility region, etc...) within the constraints of the
 * map bounds defined above.  We try to squeeze it into what little space we
 * have... using one bit in an int for each square centimeter like so:
 * 
 * 1  2  3  4     ^
 * 5  6  7  8     |
 * 9  10 11 12    Y
 * 13 14 15 16      X - >
 *
 * So bit 1 represents the upper-leftmost cm^2 in a rectangle of floor space,
 * while bit 16 represents the lower-rightmost cm^2.
 *
 * Upper left corner is 0,0... which corresponds to the first int in the array.
 */
#define CM_PER_TILE (4)
int16_t* g_pMap;

/**
 * Represents a pose... 
 *
 * Upper left corner is 0,0
 */
typedef struct sPose
{
    uint16_t x;     /**< x displacement in mm; ~= 64m      */
    uint16_t y;     /**< y displacement in mm; ~= 64m      */
    uint16_t theta; /**< rotation in 0.1 degree increments */
} Pose;

/**
 * Number of values in the theta field per degree
 *
 * Note: 10 ticks/deg * 360 degrees = 3600 ticks ... So we only use 3600
 * values in the 12 bit theta field of the particle (of 4096).  Makes for more
 * happy math.
 */
#define TICKS_PER_DEGREE 10 

/**
 * Initialize the mapping components
 */
void mappingInit(); 
/**
 *
 */
void mappingRecordMap(); 
/**
 * Render the map by converting between our internal pose representation and 
 * the map representation, then invoking some graphical crap.  Note this 
 * paints a naked map...
 */
void renderMap(); 
/**
 * Clear the map
 */
void clearMap(); 
/**
 * Render a pose on the map...
 */
void renderPose(Pose* p);

#endif


