/**
 * @file
 * 
 * @brief Random stuff lol 
 */
#include "common.h"
#include "math.h"
#include "../robostix/shared/Log.h"
#include "rand.h"
#include "rngs.h" 

/**
 * @addtogroup Utility
 * @{
 */

#define BOX_MULLER

/*
 * Mental note: 
 * float  4bytes  3.4e +/- 38 (7 digits)
 * double 8bytes  1.7e +/- 308 (15 digits)
 */

static BOOL g_init = FALSE; 

/******************************************************************************/
void randInit()
{
    if (!g_init)
    {
        Log("Initializing random API...\n"); 

#if defined USE_RNGS        
        PlantSeeds(-1);
#else
        srand((unsigned)time());
#endif
        g_init = TRUE; 
    }
}
/******************************************************************************/
int randI(void)
{
#if defined USE_RNGS
    return RandomI();
#else
    return rand();
#endif
}
/******************************************************************************/
float randF(void)
{
#if defined USE_RNGS
    return (float)Random();
#else
    ? return ((float)rand() / 0x7fffffff); /* fix */
#endif
}
/******************************************************************************/
float randN()
{   
#if defined USE_RNGS

    return (float)Normal(0, 1);

#elif defined BOX_MULLER
#error untested
    /**@todo implement lookups for sine and cosine funcs to save CPU cycles!*/
    /*
     * Straight from the horse's mouth at 
     * http://www.mail-archive.com/edstat@jse.stat.ncsu.edu/msg07868.html : 
     *
     *   Generate uniform (-1,1) variates V1,V2 until
     *     S = V1^2 + V2^2 <1
     *   then return
     *     x = V1*sqrt(-2ln(S)/S)
     *     y = V2*sqrt(-2ln(S)/S).
     */
    return sqrt(-2*ln(RANDF)) * cos(2 * M_PI * RANDF);

#else
#error untested
    /* Marsaglia's random-time algorithm... */
    float x1, x2, w, y;    

    do {
        x1 = 2.0 * RANDF - 1.0;
        x2 = 2.0 * RANDF - 1.0;
        w = x1 * x1 + x2 * x2;
    } while ( w >= 1.0 );
    
    w = sqrt( (-2.0 * ln( w ) ) / w );
    y = x1 * w;
    return y; 

#endif
}

/** @} */
