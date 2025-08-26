/**
 * @file
 * 
 * 
 */
#include "common.h"
#include "localize.h"
#include "map.h"
#include "../robostix/shared/Log.h"
#include "motion.h"
#include "vision.h"
#include "rand.h"
#include "task.h"
#include "vision.h"
#include "malloc.h"

/**
 * @add2group Localization
 * @{
 */

/****************************** DATA ********************************************/

/****************************** FORWARD DECLARATIONS ****************************/

/****************************** GLOBAL ******************************************/


/********************************************************************************/

/****************************** LOCAL *******************************************/

/**
 * The actual particles to be used in the PDF representation
 *@{
 */
static PDF* pdf;
static PDF* pdfOld;
static PDF pdfStorage1;
static PDF pdfStorage2;
/**@}*/

float gResampleThreshold; 
BOOL gSensorCorrection = TRUE; 

static char* szTaskName = "LocalizationShell";
 
PDF_LOG_TYPE g_printPDF = CONTINUOUS;
//PDF_LOG_TYPE g_printPDF = ONE_SHOT;

FeatureType gFeature = OPTIMAL;

/*****************************************************************************/
void generateParticle(Particle* particle)
{
    particle->weight = INIT_WEIGHT;

    particle->p.theta = randI() % MAX_THETA; 
    particle->p.x = randI() % ENV_BOUND_X_MM;
    particle->p.y = randI() % ENV_BOUND_Y_MM;
    
    LogDebug("  Generated: %s\n", localizationFormatPose(&particle->p));
}
/*****************************************************************************/
void localizationInit(Pose* p, BOOL sensorCorrection, FeatureType f)
{
    unsigned m;

    Log("Initializing localization...\n");

    gFeature = f; 

    gSensorCorrection = sensorCorrection;
    Log(" Sensor correction is %s\n", gSensorCorrection ? "enabled" : "disabled");
    
    if (p) 
    { 
        Log(" Initial pose supplied (%fx\" %fy\" %d degrees), tracking position.\n", 
                 p->x * INCHES_PER_MM, 
                 p->y * INCHES_PER_MM, 
                 p->theta / TICKS_PER_DEGREE); 
    }
    else { Log(" No initial pose supplied, presuming global localization required.\n");  }

    randInit();

    if (!FAILED(visionInit()))
    {
        gResampleThreshold = MAX_WEIGHT / NUM_PARTICLES;
        
        /*
         * Set the pdf pointers
         */
        pdf    = &pdfStorage1;
        pdfOld = &pdfStorage2; 
        
        /*
         * Initialize particles
         */
        printf("Initializing PDF with %d particles [%.4fw]...\n", NUM_PARTICLES, INIT_WEIGHT); 
        
        for (m = 0; m < NUM_PARTICLES; m++)
        {
            /* 
             * We ensure that all particle weightings sum to MAX_WEIGHT initially, 
             * this will get updated during the normalization step at the end of 
             * each pass.
             *
             * Note the weightings are simply scaled to the available size of the
             * storage (weight field of particle structure).  This doesn't affect
             * anything really... (other than some lost precision), the importance
             * of the weighting lies in it's relativity to the other particles.  So
             * it matters not whether your scale is [0 .. 1], [-500 ... 500] or [0
             * .. 4096]...
             *
             * Note pdf is generated from pdfOld in the resample step, so we only
             * need to initialize the 'old' set
             */
            
            if (p) 
            {
                (*pdfOld)[m].p = *p; 
                (*pdfOld)[m].weight = INIT_WEIGHT; 
            }
            else 
            {
                generateParticle(&(*pdfOld)[m]); 
            }
        }
        
        /*
         * Render the map to provide a visual aid... much easier to determine the 
         * correctness of things with this. 
         */
        //renderMap(); 
    }
    else { LogError("Failed to initiatlize camera API!\n"); }
        
    LogVerbose(" done.\n");
}
/*****************************************************************************/
const char* localizationFormatPose(Pose* p)
{
    static char zaPose[100]; 
    sprintf(zaPose, "%6.2f x %6.2f y / %3d degrees", 
           p->x * INCHES_PER_MM, 
           p->y * INCHES_PER_MM, 
           p->theta / TICKS_PER_DEGREE);

    return zaPose; 
}
/*****************************************************************************/
const char* localizationFormatParticle(Particle* p)
{
    static char zaPose[100]; 
    sprintf(zaPose, "%6.2f x %6.2f y / %3d degrees (%.6f w)", 
            p->p.x * INCHES_PER_MM, 
            p->p.y * INCHES_PER_MM, 
            p->p.theta / TICKS_PER_DEGREE, 
            p->weight);

    return zaPose; 
}
/*****************************************************************************/
void localizationPrintPDF(PDF* pdf)
{
    int i;
    
    for (i = 0; i < NUM_PARTICLES; i++)
    {
        printf("  %5d -> %s\n", i + 1, localizationFormatParticle(&(*pdf)[i])); 
    }

    fflush(stdout);
}
/*****************************************************************************/
int qsort_compare(const void* elem1, const void* elem2)
{
    static int ret;

    ret = 0; 
    if (*(float*)elem1 > *(float*)elem2)
    {
        ret = 1;
    }
    else if (*(float*)elem1 < *(float*)elem2)
    {
        ret = -1;
    }
    return ret;
}
/*****************************************************************************
 * O(N logN) select w/ replacement resample~ technique
 */
void resample(PDF* _old, PDF* _new)
{
    static float Q[NUM_PARTICLES];
    static float T[NUM_PARTICLES];
    int i, j;
    
    /*
     * Calculate the cumulative sum for the particles...  force the top value
     * to 1, as the FP errors will likely compound in result in the violation
     * of the precondition that the weights sum to 1.  Though this would only
     * be problematic if we managed to generate a 1 randomly in the population
     * of T below.
     */
    for (j = 0; j < NUM_PARTICLES; ++j)
    {
        Q[j] = (*_old)[j].weight + (j ? Q[j-1] : 0.0f);
        LogDebug("  P%d csum: %f\n", j, Q[j]);
    }
    Q[j ? j - 1 : 0] = 1; 

    /*
     * Generate an array of random numbers to use to facilitate selection, 
     * and sort them.
     */
    for (i = 0; i < NUM_PARTICLES; ++i)
    {
        T[i] = randF();
    }

    qsort(T, NUM_PARTICLES + 1, sizeof(float), qsort_compare);
    
    for (i = 0; i < NUM_PARTICLES; ++i)
    {
        LogDebug("  %d selector: %f\n", i, T[i]);
    }

    /*
     * Propagate each particle between 0 - n times.  The weight of each particle 
     * (the 'gap' in the cumsum array) will dictate how likely the particle is to 
     * be assigned a spot (or spots) in the new generation.
     */
    i = 0; 
    j = 0;
    while ((i < NUM_PARTICLES) && (j < NUM_PARTICLES))
    {
        if (T[i] <= Q[j]) 
        {
            if (0.0f == (*_old)[j].weight) 
            {
                LogError("Attempt to propagate a zero weight particle: %i (%s)\n", i, localizationFormatParticle(&(*_old)[j]));
            }
            LogDebug("  propagating %i (%s)\n", i, localizationFormatParticle(&(*_old)[j]));
            (*_new)[i++] = (*_old)[j];  
        }
        else { j++; }
    }

    if (j >= NUM_PARTICLES) { LogError("Failed to assign all particles!\n"); }
}
/*****************************************************************************/
void localize()
{
    static res;
    static unsigned m;
    static unsigned index;
    static float quality; 
    static PDF* pdfSwap;
    static NORMALIZER norm = 0;
    static BOOL seeded = FALSE; 
    static float confidence = 0;
    static float rnd = 0; 
    static Pose p; 
    static Feature f;
    static IMAGE img = {0};

    //doh, no mallinfo/malloc_stats()?
    //LogVerbose("<<heap stats: %d alloc'd / %d free\n", mallinfo.uordblks, mallinfo.fordblks);
    //malloc_stats(0); 

    /*
     * Acquire the feature from the vision sensor
     */
    f.type = gFeature; 

    CHKTIME(res = cameraGrabFrame(&img));
    if (!FAILED(res))
    {
        CHKTIME(res = visionFeatureGet(&img, &f));
        if (!FAILED(res))
        { 
            /*
             * RESAMPLING 
             *
             * Generate a new particle based on existing particle weights.  
             *
             */
            printf("\n[*] Old population...\n"); 
            //localizationPrintPDF(pdfOld);

            printf("\n[*] Sampled feature...\n"); 
            visionFeaturePrint(&f, stdout); //<-netcat
            visionFeaturePrint(&f, stderr); //<-terminal

            if (CFG_RESAMPLE) 
            { 
                resample(pdfOld, pdf);
            }
            else { pdf = pdfOld; }
        
            confidence = getPose(&p); 
            printf("\n[*] Position estimate: %s [ %.2f ]\n", localizationFormatPose(&p), confidence);
            fflush(stdout);
            LogVerbose("\n[*] Position estimate: %s [ %.2f ]\n", localizationFormatPose(&p), confidence);

            printf("\n[*] Resampled distribution...\n");
            //localizationPrintPDF(pdf); 

            LogVerbose("\n[*] Applying motion/sensor models...\n"); 
            for (m = 0; m < NUM_PARTICLES; m++)
            {         
                INTERACTIVE_BREAK;

                /*
                 * PREDICTION 
                 *
                 * Revise particle position based on motion since last measurement
                 */
#if CFG_SENSOR_RESAMPLE
                rnd = randF() / NUM_PARTICLES; 
                if (rnd < (*pdf)[m].weight)
                {
#endif
                    modelMotion(&((*pdf)[m].p));
#if CFG_SENSOR_RESAMPLE
                }
                else 
                {
                    CHKTIME(visionModelMotion(&img, f.type, &((*pdf)[m].p)));
                    LogDebug("Introduced dual sample (%s)...\n", localizationFormatPose(&((*pdf)[m].p))); 
                }
#endif
                
                INTERACTIVE_BREAK;
                
                /*
                 * CORRECTION 
                 *
                 * Particle reweighted based on image correlation results... get the
                 * quality of the match and use that value to update the weight. 
                 */
                if (gSensorCorrection) 
                {
                    visionFeatureLibraryMatch(&f, &((*pdf)[m].p), &quality);
                    
                    (*pdf)[m].weight = quality * MAX_WEIGHT;
                    INTERACTIVE_BREAK;
                }      
                
                /*
                 * Finished with this particle, update the sum for later normalization
                 */
                norm += (*pdf)[m].weight;
            }

            INTERACTIVE_BREAK;
        
            /*
             * NORMALIZATION
             * 
             * Normalize the weights...    
             */
            LogVerbose("[*] Normalizing...\n");
            for (m = 0; m < NUM_PARTICLES; m++)
            {
                (*pdf)[m].weight = ((*pdf)[m].weight / norm) * MAX_WEIGHT; 
            }
            printf("\n[*] Updated population...\n"); 
            if (NONE != g_printPDF) 
            {
                localizationPrintPDF(pdf);

                if (ONE_SHOT == g_printPDF) { g_printPDF = NONE; }
            }
        
            INTERACTIVE_BREAK;

            pdfSwap = pdfOld;
            pdfOld = pdf;
            pdf = pdfSwap;

            visionFeatureDestroy(&f); 
        }
        else { LogError("Failed to retrieve vision data to drive particle update!\n"); }
    
        norm = 0;
        
        free(img.p);
        img.p = 0;
    }
    else { LogError("Failed to retrieve sample image\n"); }
}
/*****************************************************************************/
float getPose(Pose* p)
{
    float avgDeviation, confidence; 
    int m, x, y, t;
    
    x = 0; 
    y = 0; 
    t = 0; 

    /*
     * Compute the center of mass, the result will be squirelly when the PDF
     * hasn't collapsed on a single point...
     */
    for (m = 0; m < NUM_PARTICLES; m++)
    {
        x += (*pdf)[m].p.x;
        y += (*pdf)[m].p.y;
        t += (*pdf)[m].p.theta; 
    }

    p->x = x / NUM_PARTICLES; 
    p->y = y / NUM_PARTICLES;
    p->theta = t / NUM_PARTICLES; 

    /*
     * ... so we attempt a rough guess as to how confident we are, based on the 
     * average particle distance from that center of mass
     */
    x = 0; 
    y = 0; 
    t = 0; 

    for (m = 0; m < NUM_PARTICLES; m++)
    {
        x += abs((*pdf)[m].p.x - p->x); 
        y += abs((*pdf)[m].p.y - p->y); 
        t += abs((*pdf)[m].p.theta - p->theta); 
    }

    x /= NUM_PARTICLES; 
    y /= NUM_PARTICLES; 
    t /= NUM_PARTICLES; 

    /*
    LogVerbose("Pose confidence: %.2fx %.2fy %.2ft\n", 
               (float)x/ENV_BOUND_X_MM, 
               (float)y/ENV_BOUND_Y_MM, 
               (float)t/MAX_THETA); 
    */
    avgDeviation = ((float)x / ENV_BOUND_X_MM + (float)y / ENV_BOUND_Y_MM) / 2; 
    confidence = 1 - avgDeviation;
    if (confidence < 0) { confidence = 0; }

    LogVerbose("Average deviation: ~%.4f\"", (avgDeviation * ENV_BOUND_X_MM) / MM_PER_INCH);
     
    return confidence; 
}
void* localizationShell(void* foo);
/********************************************************************************/
RESULT startLocalizationShell()
{
    RESULT res = ERROR; 

    spawnTask(LOCALIZATION_SHELL, szTaskName, localizationShell); 

    return res; 
}
/********************************************************************************/
void stopLocalizationShell()
{
    killTask(LOCALIZATION_SHELL); 
};

/** ****************************************************************************
 * 
 */
void* localizationShell(void* foo)
{
    RESULT res = OK; 

    printf("Localization shell enabled, mash <enter> to dump PDF to stdout ('g' to stream PDF)..."); 

    while (SHUTDOWN != res)
    {
        res = taskWait(LOCALIZATION_SHELL, 0);
        if (res == TIMEOUT) 
        {
            switch (getc(stdin)) 
            {
            case '\n':
                g_printPDF = ONE_SHOT; 
                break; 
            case 'g':
                g_printPDF = CONTINUOUS; 
                break; 
            default: break; 
            }
        }
    }
    return 0; 
}

/** @} */
