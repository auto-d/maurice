/**
 * @file
 * 
 * @brief Localization support
 * 
 * @defgroup Localization
 * @ingroup Maurice
 */
#ifndef _LOCALIZE_H_
#define _LOCALIZE_H_

#include "Config.h"
#include "common.h"
#include "map.h"
#include "vision.h"

/*
 * The weight type and the largest weighting value, this just simplifies writing
 * code for all platforms
 */
typedef float WEIGHT;
typedef float NORMALIZER;
#define MAX_WEIGHT 1.0f
#define LOG_WEIGHT "%f"
#define INIT_WEIGHT (MAX_WEIGHT / NUM_PARTICLES)

/**
 * Represents a particle... occupies a total of 10 bytes, I believe
 */
typedef struct sParticle
{
    Pose   p;      /**< the pose of the particle */
    WEIGHT weight; /**< particle weight; 2^16 = 65536 different weights  */
} Particle;


typedef Particle PDF[NUM_PARTICLES]; 

typedef enum 
{
    NONE, 
    ONE_SHOT, 
    CONTINUOUS
} PDF_LOG_TYPE;

extern PDF_LOG_TYPE g_printPDF; 

/**
 * Initialize, mapping initialization should already have been performed
 *
 * @param p the initial pose of the robot, if known
 * @param sensorCorrection whether or not to integrate the sensor model
 * @param f the feature to use during localization
 */
void localizationInit(Pose* p, BOOL sensorCorrection, FeatureType f);
/**
 *
 */
const char* localizationFormatPose(Pose* p);
/**
 *
 */
const char* localizationFormatParticle(Particle* p);
/**
 *
 */
void localizationPrintPDF(PDF* pdf);
/**
 * (Re)localize the robot based on a given movement
 */
void localize();
/**
 * Retrieve an estimate of the robot's current position 
 * 
 * @return the measure of how well the particles agree with respect to the arena dimensions
 */
float getPose(Pose* p);

/**
 * Starts teh localization shell
 *
 * @return Whether or not the task was started successfully
 */
RESULT startLocalizationShell(); 
/**
 * Stop it
 */
void stopLocalizationShell();

#endif


