/**
 * @file
 * 
 * @brief Vision stuff
 * 
 * @defgroup Vision
 * @ingroup Maurice
 */
#ifndef _VISION_H_
#define _VISION_H_

#include "common.h"
#include "map.h"

/**
 * @addtogroup Vision
 * @{
 */

/**
 * @todo decide whether or not we should just process the raw Bayer (or
 * sequential RGB) image format or convert to RGB first...
 */

/** Define the color types, drives the size of the image storage */
typedef enum { COLOR_RED, COLOR_GREEN, COLOR_BLUE, MONO, RGB } COLOR;

/**
 * Abstracts the common image features... 
 */
typedef struct image
{
    COLOR          color;  /**< image color  */ 
    unsigned char* p;      /**< ptr to image */    
    unsigned char  x;      /**< the x dim    */
    unsigned char  y;      /**< the y dim    */
} IMAGE; 

/**
 * Assume each pixel is 1 byte/2^8/256 bits deep...  we could work in a
 * variable depth to the images and histograms easily enough, but who cares
 * really. Leave it for someone else to do. 
 */
#define HISTOGRAM_BINS 28

/**
 * Color histogram'mer
 */ 
typedef unsigned short Histogram[HISTOGRAM_BINS]; 

typedef struct colorhistogram
{
    Histogram r; 
    Histogram g; 
    Histogram b; 
} ColorHistogram; 


/**
 * Initialize the vision library
 */
RESULT visionInit(void); 

/**@todo relocate image library source */
/** 
 * Image library index format.  Ought to be opaque... meh. 
 */
typedef struct
{ 
#define LIBRARY_INDEX_VERSION 1
    int         version;         /**< version of the index                      */
    char        path[MAX_PATH];  /**< full path to the root of the library      */
    COLOR       color;           /**< color information contained in the lib    */
    unsigned    entries;         /**< number of entries in the lib              */    
} ImageLibrary; 
/**
 * Create a new library
 * 
 * @return INVALID_ARGUMENT if library can't be created
 */
RESULT imageLibraryCreate(char* libraryPath, ImageLibrary* library);
/** 
 * Open an existing library
 *
 * @return NOT_FOUND if lib path is invalid
 */
RESULT imageLibraryOpen(char* libraryPath, ImageLibrary* library);
/**
 * Persist an existing image library 
 */
RESULT imageLibraryWrite(ImageLibrary* library);
/** 
 * Add an entry to the library
 *
 */
RESULT imageLibraryAddEntry(ImageLibrary* library, IMAGE* img, Pose* p);
/** 
 * Retrieve an entry from the library
 *
 */
RESULT imageLibraryGetEntry(ImageLibrary* library, unsigned index, IMAGE* img, Pose* p);

/** 
 * Type of feature
 */
typedef enum
{
    COLOR_HISTOGRAM,
    SMOOTH_HISTOGRAM, 
    EDGE_HISTOGRAM,
    OPTIMAL
} FeatureType;
/**
 * Blended feature info consisting of averaged color histogram 
 * and edge data color histogram
 */
typedef struct 
{
    ColorHistogram ch;   
    ColorHistogram ech; 
} Optimal; 
/** 
 * Feature data 
 *
 * @note should have an opaque version for clients
 */
typedef struct
{
    FeatureType type; 
    union 
    { 
        /* COLOR_HISTOGRAM, SMOOTH_HISTOGRAM, EDGE_HISTOGRAM*/
        ColorHistogram ch;
        /* OPTIMAL */
        Optimal opt; 
    }; 

} Feature;
/**
 * Smooth an image via pixel averaging
 */
RESULT visionSmooth(IMAGE* src, IMAGE* dest);
/**
 * Apply edge detection to source image
 */
RESULT visionEdgeDetect(IMAGE* src, IMAGE* dest);
/**
 * Print an ASCII representation of an image to stdout
 */ 
void visionPrintImageAscii(IMAGE* img, BOOL highRez); 
/**
 * Match a feature library
 *
 * @param f the feature to match
 * @param p the reference position
 * @param q the quality of the resulting match
 */
RESULT visionFeatureLibraryMatch(Feature* f, Pose* p, float* q);
/**
 * Find the best match in the feature library 
 * 
 * @param f the feature to use in library comparisons
 * @param p the best match pose
 */
RESULT visionFeatureLibraryBestMatch(Feature* f, Pose* p); 
/**
 * Obtain a feature from the vision sensor, client must call visionDestroyFeature 
 * to deallocate resources used by the feature
 *
 * @param img the image to generate the feature from
 * @param f the feature, f.type calls out the variety the client is after
 */
RESULT visionFeatureGet(IMAGE* img, Feature* f); 
/**
 * Print a textual representation of a feature to stdout
 */
void visionFeaturePrint(Feature* f, FILE* fp); 
/**
 * Destroy a previously acquired feature
 *
 * @param f the feature to destroy
 */
RESULT visionFeatureDestroy(Feature* f); 
/**
 * Model motion based strictly on vision input
 */
void visionModelMotion(IMAGE* img, FeatureType type, Pose* p);
/**
 * Generate gaussian noise in the sample image
 */
void visionGenerateNoiseFast(IMAGE* img); 
void visionGenerateNoiseGaussian(IMAGE* img); 


/** Header for an entry in the image library*/
typedef struct
{
    Pose           p;  /**< robot pose associated with this entry               */
    ColorHistogram ch; /**< duh!                                                */
} ColorHistogramLibraryEntry;

/** 
 * Feature library format
 */
typedef struct
{
#define COLOR_HISTOGRAM_INDEX_VERSION 1
    int         version; 
    char        path[MAX_PATH]; 
    unsigned    entries;
    ColorHistogramLibraryEntry* chList; 
} ColorHistogramLibrary; 

typedef float (*chCompareFn)(ColorHistogram*, ColorHistogram*);

/**
 * Create a color histogram of an image.  
 *
 * @param img   The image to operate on
 * @param cH    The color histogram of the image, preallocated!
 */
void colorHistogramGenerate(IMAGE* img, ColorHistogram* ch);
/**
 * Print a color histogram to stdout
 */
void colorHistogramPrint(ColorHistogram* ch, FILE* fp); 
/**
 * Create a feature library from an image library
 */
RESULT colorHistogramLibraryCreate(char* path, ColorHistogramLibrary* chLibrary, ImageLibrary* library); 
/**
 * Load a copy of the library into memory
 */
RESULT colorHistogramLibraryOpen(const char* path, ColorHistogramLibrary* library); 
/**
 * Write a feature library to disk
 */
RESULT colorHistogramLibraryWrite(ColorHistogramLibrary* library);
/**
 * Destroy a feature library
 */
RESULT colorHistogramLibraryDestroy(ColorHistogramLibrary* library);
/**
 * comparison func
 */
float colorHistogramNaiveCompare(ColorHistogram* ch1, ColorHistogram* ch2);
/**
 * comparison func
 */
float colorHistogramNaiveCompare2(ColorHistogram* ch1, ColorHistogram* ch2);
/**
 * comparison func
 */
float colorHistogramEdgeCompare(ColorHistogram* ch1, ColorHistogram* ch2);
/**
 * Match an image to the library
 */
float colorHistogramLibraryNaiveMatch(ColorHistogramLibrary* library, Pose* p, ColorHistogram* ch, chCompareFn fn); 
float colorHistogramLibraryAreaMatch(ColorHistogramLibrary* library, Pose* p, ColorHistogram* ch, chCompareFn fn);
void  colorHistogramLibraryBestMatch(ColorHistogramLibrary* library, Pose* p, ColorHistogram* ch, chCompareFn fn);

/** @} */
#endif


