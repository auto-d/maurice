/**
 * @file
 * 
 * Implementation of vision related stuff
 */
#include <sys/types.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include "vision.h"
#include "map.h"
#include "Log.h"
#include "motion.h"
#include "localize.h"
#include "task.h"
#include "camera.h"
#include "strutil.h"
#include "file.h"
#include "common.h"
#include "rand.h"

/****************************** DATA ********************************************/

/* 
 * Fast and loose noise floor, determined from multiple pulls with lens cap on.
 */
static const ColorHistogram chNoiseFloor = 
{
    { 0, 0, 0, 0, 5, 27, 58, 70, 53, 27, 8, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 4, 18, 42, 60, 61, 41, 17, 6, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 2, 0, 0, 0, 3, 17, 43, 68, 60, 36, 14, 5, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }
};

/* max */ 
static const ColorHistogram chMax[] =
{ 
    {0, 13, 66, 104, 86, 87, 78, 89, 73, 75, 77, 70, 64, 64, 56, 48, 45, 46, 50, 45, 34, 24, 17, 13, 13, 11, 10, 50 },
    { 15, 58, 96, 85, 80, 85, 75, 83, 90, 85, 73, 58, 51, 29, 20, 13, 11, 11, 7, 7, 5, 7, 5, 3, 3, 3, 3, 19 },
    { 43, 128, 129, 108, 93, 89, 73, 43, 22, 17, 13, 8, 6, 5, 5, 4, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 0, 14 },
};
static const int normalizerMax = 3312; 

/* max - floor */
static const ColorHistogram chBase[] = 
{
    { 0, 13, 66, 104, 81, 60, 20, 19, 20, 48, 69, 68, 64, 64, 56, 48, 45, 46, 50, 45, 34, 24, 17, 13, 13, 11, 10, 50 },
    { 15, 58, 92, 67, 38, 25, 14, 42, 73, 79, 72, 58, 51, 29, 20, 13, 11, 11, 7, 7, 5, 7, 5, 3, 3, 3, 3, 19 },
    { 41, 128, 129, 108, 90, 72, 30, -25, -38, -19, -1, 3, 5, 5, 5, 4, 3, 3, 3, 3, 3, 3, 3, 1, 1, 1, 0, 14 },
};
static const int normalizerBase = 2563;
/****************************** FORWARD DECLARATIONS ****************************/

/****************************** GLOBAL ******************************************/

/** Header for an entry in the image database*/
typedef struct
{
#define IMAGE_LIBRARY_ENTRY_VERSION 1
    short    version;  /**< version of the entry                                */
    Pose     p;        /**< robot pose associated with this entry               */
    short    x;        /**< number of pixels in the x dim                       */
    short    y;        /**< number of pixels in the y dim                       */ 
} EntryHeader;

/********************************************************************************/
RESULT visionInit(void)
{
    randInit();
    return cameraInit(); 
}
#define LIBRARY_INDEX_FILE       "db.index"
#define LIBRARY_ENTRY_SUFFIX     ".img"
#define OCCUPIED_POSITION_MARKER "XxXxX"                    

/******************************************************************************/
RESULT imageLibraryCreate(char* libraryPath, ImageLibrary* library)
{
    RESULT res = INVALID_ARGUMENT; 
    
    library->version = LIBRARY_INDEX_VERSION; 
    strcpy(library->path, libraryPath); 

    if (library->path[strlen(library->path) - 1] != '/')
    {
        strcat(library->path, "/");
    }

    library->color   = RGB; 
    library->entries = 0;

    mkdir(library->path, S_IRWXU | S_IRWXG);

    res = imageLibraryWrite(library); 
    if (!FAILED(res))
    {
        Log("Created new image library @ %s.\n", libraryPath); 
    }

    return res; 
}
/******************************************************************************/
RESULT imageLibraryOpen(char* libraryPath, ImageLibrary* library)
{
    RESULT res = NOT_FOUND; 
    char indexFile[MAX_PATH] = {0}; 
    
    strcpy(library->path, libraryPath); 

    if (library->path[strlen(library->path) - 1] != '/') { strcat(library->path, "/"); }

    strcpy(indexFile, library->path); 
    strcat(indexFile, LIBRARY_INDEX_FILE);

    FILE* fp = fopen(indexFile, "r"); 
    if (fp)
    {                    
        size_t bytes;
    
        bytes = fread(library, 1, sizeof(ImageLibrary), fp);
        fclose(fp); 

        if (sizeof(ImageLibrary) == bytes) 
        {
            if (LIBRARY_INDEX_VERSION == library->version)
            {
                strcpy(library->path, libraryPath); 
                if (library->path[strlen(library->path) - 1] != '/') { strcat(library->path, "/"); }

                imageLibraryWrite(library); 

                res = OK; 
                LogVerbose("Loaded image library @ %s\n", (int)libraryPath);
            }
            else 
            {
                res = WRONG_VERSION; 
                LogError("Incorrect library version: %d (expected %d)\n", library->version, LIBRARY_INDEX_VERSION); 
            }
        }
	else 
        { 
            res = IO_ERROR; 
            LogError("Failed to read library index %s (expecting %d bytes, read %d)\n", (int)indexFile, sizeof(ImageLibrary), bytes); 
        }
    }
    else { LogError("Failed to open library index %s\n%s\n", (int)indexFile, strerror(errno)); }

    return res; 
} 
/******************************************************************************/
RESULT imageLibraryWrite(ImageLibrary* library)
{
    RESULT res = INVALID_ARGUMENT;
    char indexFile[MAX_PATH] = {0}; 
    
    strcpy(indexFile, library->path);    
    strcat(indexFile, LIBRARY_INDEX_FILE);

    FILE* fp = fopen(indexFile, "w"); 
    if (fp)
    {        
        fwrite(library, 1, sizeof(ImageLibrary), fp);         
        fclose(fp);
        
        res = OK; 

        LogDebug("Updated image library index %s\n", indexFile);
    }
    else { LogError("Failed to open library index file: %s\n%s\n", indexFile, strerror(errno)); }

    return res; 
}
/******************************************************************************/
RESULT imageLibraryAddEntry(ImageLibrary* library, IMAGE* img, Pose* p)
{
    RESULT res = INVALID_ARGUMENT; 
    char imageFile[MAX_PATH] = {0};
    
    if (img->color == library->color)
    {
        res = IO_ERROR; 

        library->entries += 1;

        strcpy(imageFile, library->path); 
        sprintf(&(imageFile[strlen(imageFile)]), "%d%s", library->entries, LIBRARY_ENTRY_SUFFIX);

        FILE* fp = fopen(imageFile, "w"); 
        if (fp)
        {
            EntryHeader header = {0}; 
            size_t bytes; 

            header.version = IMAGE_LIBRARY_ENTRY_VERSION; 
            header.p       = *p; 
            header.x       = img->x; 
            header.y       = img->y; 

            LogDebug(" Adding new entry %s\n", (int)imageFile); 
            LogDebug(" Writing header [ver %d; px %d; py %d; pt%d; x %d; y %d]\n", 
                       header.version,
                       header.p.x,
                       header.p.y,
                       header.p.theta,
                       header.x, 
                       header.y);

            bytes = fwrite(&header, 1, sizeof(EntryHeader), fp); 
            if (bytes == sizeof(EntryHeader)) 
            {
                if (img->p) 
                {
                    LogDebug(" Writing image (%d x %d pixels, %d bytes)\n", img->x, img->y, img->x * img->y * 3); 
                    bytes = fwrite(img->p, 1, img->x * img->y * 3, fp);
                    if (bytes == (img->x * img->y * 3))
                    {
                        res = OK; 
                    }
                    else { LogError(" Write failed... wrote %d bytes (expected %d).\n", bytes, img->x * img->y * 3); }
                }
                else 
                {
                    LogVerbose(" No image data supplied, presuming occupied position\n"); 
                    bytes = fwrite(OCCUPIED_POSITION_MARKER, 1, 5, fp);

                    res = OK; 
                }
            }
            else { LogError(" Write failed... wrote %d bytes (expected %d).\n", bytes, sizeof(EntryHeader)); }
 
            fclose(fp);
        }
        else { LogError(" Failed to open %s.\n%s\n", imageFile, strerror(errno)); }
        
        if (FAILED(res))
        { 
            library->entries -= 1;
        }

        imageLibraryWrite(library); 
    }
    else  { LogError("Invalid color info supplied %d, expected %d\n", img->color, library->color); }

    return res; 
}
/******************************************************************************/
RESULT imageLibraryGetEntry(ImageLibrary* library, unsigned index, IMAGE* img, Pose* p)
{
    RESULT res = IO_ERROR; 

    char imageFile[MAX_PATH] = {0};
    
    strcpy(imageFile, library->path); 
    sprintf(&(imageFile[strlen(imageFile)]), "%d%s", index, LIBRARY_ENTRY_SUFFIX);
    FILE* fp = fopen(imageFile, "r"); 
    if (fp)
    {
        EntryHeader header = {0}; 
        unsigned size; 
        size_t read; 

        LogVerbose(" Reading entry %s\n", (int)imageFile); 

        read = fread(&header, 1, sizeof(EntryHeader), fp); 
        if (read == sizeof(EntryHeader)) 
        {
            LogVerbose(" Read header [ver %d; px %d; py %d; pt%d; x/%d; y/%d]\n", 
                       header.version,
                       header.p.x,
                       header.p.y,
                       header.p.theta,
                       header.x, 
                       header.y);

            *p = header.p; 
  
            img->x = header.x; 
            img->y = header.y; 

            size = img->x * img->y * 3;  //Only RGB at the moment
            if (0 == size) { size = strlen(OCCUPIED_POSITION_MARKER); }

            img->p = malloc(size); 
            if (img->p) 
            {
                LogVerbose(" Reading image (%d x %d pixels, %d bytes)\n", img->x, img->y, size); 

                read = fread(img->p, 1, size, fp);
                if (read == size)
                {
                    if (strlen(OCCUPIED_POSITION_MARKER) != size)
                    {
                        res = OK;
                    }
                    else { res = EMPTY; } 
                }
                else { LogError(" Read failed... read %d bytes (expected %d).\n", read, size); }
            } 
            else { LogError(" Failed to allocate memory for image!\n"); }
        }
        else { LogError(" Read failed... read %d bytes (expected %d).\n", read, sizeof(EntryHeader)); }
 
        fclose(fp);
    }
    else { LogError(" Failed to open %s.\n%s\n", imageFile, strerror(errno)); }

    return res; 
}
/******************************************************************************/
#define RED_PIXEL(__img,__x,__y)   (__img->p[__y * __img->x * 3 + __x * 3])
#define GREEN_PIXEL(__img,__x,__y) (__img->p[__y * __img->x * 3 + __x * 3 + 1])
#define BLUE_PIXEL(__img,__x,__y)  (__img->p[__y * __img->x * 3 + __x * 3 + 2])

#define MASK_DIM (3)
/******************************************************************************/
void visionConvolve3x3(IMAGE* img, int x, int y, int mask[3][3], IMAGE* dest)
{    
    static int i, iy, j, jx, norm, r, g, b; 

    norm = 0; 
    r = 0; 
    g = 0; 
    b = 0; 

    /*
     * Convolve a 3x3 matrix about the point x/y and return the result
     * 
     * @note not thread safe
     */
    for (i = 0; i < MASK_DIM; i++)
    {
        iy = i + y - 1; 

        if ((iy >= 0) && (iy < img->y))
        {
            for (j = 0; j < MASK_DIM; j++)
            {
                jx = j + x - 1; 
                
                if ((jx >= 0) && (jx < img->x))
                {
                    r += mask[i][j] * RED_PIXEL(img, jx, iy); 
                    g += mask[i][j] * GREEN_PIXEL(img, jx, iy); 
                    b += mask[i][j] * BLUE_PIXEL(img, jx, iy); 

                    norm += mask[i][j]; 
                }
            }
        }
    }
    
    if (!norm) { norm = 1; }

    RED_PIXEL(dest, x, y)   = abs((unsigned)(r / norm)); 
    GREEN_PIXEL(dest, x, y) = abs((unsigned)(g / norm)); 
    BLUE_PIXEL(dest, x, y)  = abs((unsigned)(b / norm)); 
}
/******************************************************************************/
static int gSmoothMask[MASK_DIM][MASK_DIM] = 
{
    { 1, 2, 1 },
    { 2, 4, 2 },
    { 1, 2, 1 }
};

RESULT visionSmooth(IMAGE* src, IMAGE* dest)
{
    RESULT res = INVALID_ARGUMENT; 
    int x,y; 

    if (src && dest && src->p && dest->p)
    {
        dest->color = src->color;

        for (y = 0; y < src->y; y++)
        {
            for (x = 0; x < src->x; x++)
            {
                visionConvolve3x3(src, x, y, gSmoothMask, dest); 
            }
        }

        res = OK; 
    }
    
    return res; 
}
/******************************************************************************/
static int gSobelHMask[MASK_DIM][MASK_DIM] = 
{
    {  1,  2,  1 },
    {  0,  0,  0 },
    { -1, -2, -1 }
};
static int gSobelVMask[MASK_DIM][MASK_DIM] = 
{
    { -1, 0, 1 },
    { -2, 0, 2 },
    { -1, 0, 1 }
};

static IMAGE gTemp1, gTemp2;
static unsigned char gBuf1[87 * 143 * 3]; 
static unsigned char gBuf2[87 * 143 * 3]; 

RESULT visionEdgeDetect(IMAGE* src, IMAGE* dest)
{
    RESULT res = INVALID_ARGUMENT; 
    int x,y;

    /*
     * Ick. 
     */
    if (!gTemp1.p) 
    { 
        gTemp1.x = 87; 
        gTemp1.y = 143; 
        gTemp1.p = gBuf1; 

        gTemp2.x = 87;
        gTemp2.y = 143; 
        gTemp2.p = gBuf2; 
    }

    if (src && dest && src->p && dest->p)
    {
        dest->color = src->color; 

        for (y = 0; y < src->y; y++)
        {
            for (x = 0; x < src->x; x++)
            {
                visionConvolve3x3(src, x, y, gSobelHMask, &gTemp1);
                visionConvolve3x3(src, x, y, gSobelVMask, &gTemp2);

                RED_PIXEL(dest, x, y)   = min(RED_PIXEL((&gTemp1), x, y)   + RED_PIXEL((&gTemp2), x, y), 240);
                GREEN_PIXEL(dest, x, y) = min(GREEN_PIXEL((&gTemp1), x, y) + GREEN_PIXEL((&gTemp2), x, y), 240);
                BLUE_PIXEL(dest, x, y)  = min(BLUE_PIXEL((&gTemp1), x, y)  + BLUE_PIXEL((&gTemp2), x, y), 240);
            }
        }

        res = OK; 
    }
    
    return res; 
}
/******************************************************************************/
void visionPrintImageAscii(IMAGE* img, BOOL highRez)
{
    static const char asciiPalette[64] = "@#$%&8BMW*mwqpdbkhaoQ0OZXYUJCLtfjzxnuvcr[]{}1()|/?Il!i><+_~-;,. ";

    if (img && img->p)
    {
        int x; 
        int y; 
        int r, g, b;
        int value;

        /*          
         * Manual sez we need to double each column to get the correct aspect ratio...
         * since we're running low on screen real estate, let's just halve the 
         * rows instead by default.  This will be more than adequate for debugging.  
         *
         * Note valid RGB values are from 16-240 
         */
        for (y = 0; y < img->y; y += highRez ? 1 : 2)
        {
            for (x = 0; x < img->x; x++)
            {
                r = RED_PIXEL(img, x, y);
                g = GREEN_PIXEL(img, x, y);
                b = BLUE_PIXEL(img, x, y); 
   
                value = (r + b + g - 3 * 16) / (3 * 4);

                printf("%c", asciiPalette[64 - value]);

                if (highRez) { printf("%c", asciiPalette[64 - value]); }
            }
            printf("\n");
        }
    }
}
/******************************************************************************/
static IMAGE gImg = {0};
static unsigned char gBuf[87 * 143 * 3]; 
static IMAGE gImg2 = {0};
static unsigned char gBuf2[87 * 143 * 3]; 
RESULT visionFeatureGet(IMAGE* img, Feature* f)
{
    RESULT res = OK;
    /* ick */
    if (!gImg.p) 
    {
        gImg.p = gBuf; 
        gImg.x = 87; 
        gImg.y = 143; 

        gImg2.p = gBuf2; 
        gImg2.x = 87; 
        gImg2.y = 143; 
    }

    if (img && img->p && f)
    {
#if CFG_RECORD_IMAGES
        static ImageLibrary sampleLibrary = {0};
        static Pose p = {0}; 

        if (0 == sampleLibrary.version) 
        {
            res = imageLibraryOpen("/tmp/sample_library", &sampleLibrary); 
            if (NOT_FOUND == res) 
            {
                res = imageLibraryCreate("/tmp/sample_library", &sampleLibrary); 
            } 
        }
#endif

        switch (f->type)
        {
        case COLOR_HISTOGRAM:
            //cameraGetColorHistogram(&(f->ch));  //alternative to manual generation below
            colorHistogramGenerate(img, &(f->ch));

#if CFG_RECORD_IMAGES
            imageLibraryAddEntry(&sampleLibrary, img, &p); 
#endif
            break; 
        case SMOOTH_HISTOGRAM:
            visionSmooth(img, &gImg); 
            colorHistogramGenerate(&gImg, &(f->ch));

#if CFG_RECORD_IMAGES
            imageLibraryAddEntry(&sampleLibrary, &gImg, &p); 
#endif
            break; 
        case EDGE_HISTOGRAM: 
            visionSmooth(img, &gImg);
            visionEdgeDetect(&gImg, &gImg2); 
            colorHistogramGenerate(&gImg2, &(f->ch));

#if CFG_RECORD_IMAGES
            imageLibraryAddEntry(&sampleLibrary, &gImg2, &p); 
#endif
            break;            
        case OPTIMAL: 
            visionSmooth(img, &gImg);
            colorHistogramGenerate(&gImg, &(f->opt.ch));
            visionEdgeDetect(&gImg, &gImg2); 
            colorHistogramGenerate(&gImg2, &(f->opt.ech));

#if CFG_RECORD_IMAGES
            imageLibraryAddEntry(&sampleLibrary, &gImg2, &p); 
#endif
            break;
        default: 
            LogError("Unsupported feature type: %d\n", f->type); 
            res = INVALID_ARGUMENT; 
            break; 
        }
    }
    else { res = INVALID_ARGUMENT; } 
    
    return res; 
}
/******************************************************************************/
void visionFeaturePrint(Feature* f, FILE* fp)
{
    if (f)
    {
        switch (f->type)
        {
        case COLOR_HISTOGRAM:
        case SMOOTH_HISTOGRAM:
        case EDGE_HISTOGRAM:
            colorHistogramPrint(&(f->ch), fp);
            break;            
        case OPTIMAL: 
            colorHistogramPrint(&(f->opt.ch), fp);
            colorHistogramPrint(&(f->opt.ech), fp);
            break; 
        default: 
            LogError("Can't print unsupported feature type: %d\n", f->type); 
            break; 
        }        
    }
}
/******************************************************************************/
RESULT visionFeatureDestroy(Feature* f)
{
    RESULT res = OK;

    if (f)
    {
        switch (f->type)
        {
        case COLOR_HISTOGRAM:
        case SMOOTH_HISTOGRAM:
        case EDGE_HISTOGRAM: 
        case OPTIMAL: 
            /* No resources associated with these features*/
            break; 
        default: 
            LogError("Unknown feature type: %d\n", f->type); 
            res = INVALID_ARGUMENT; 
            break; 
        }
    }
    else { res = INVALID_ARGUMENT; } 
    
    return res; 
}
const char* CH_LIBRARY        = "/mnt/cf/gumstix/ch_library"; 
const char* CH_SMOOTH_LIBRARY = "/mnt/cf/gumstix/ch_smooth_library"; 
const char* CH_EDGE_LIBRARY   = "/mnt/cf/gumstix/ch_edge_library"; 

ColorHistogramLibrary g_chLibrary;
ColorHistogramLibrary g_chSmoothLibrary;
ColorHistogramLibrary g_chEdgeLibrary;
/*******************************************************************************/
RESULT visionFeatureLibraryMatch(Feature* f, Pose* p, float* q)
{
    RESULT res = OK;

    if (f && p && q) 
    {
        switch (f->type)
        {
        case COLOR_HISTOGRAM:
            if (0 == g_chLibrary.version)
            { 
                LogVerbose("Opening color histogram library...\n"); 
                res = colorHistogramLibraryOpen(CH_LIBRARY, &g_chLibrary);
            }
            *q = colorHistogramLibraryNaiveMatch(&g_chLibrary, p, &(f->ch), colorHistogramNaiveCompare2);
            break; 
        case SMOOTH_HISTOGRAM:
            if (0 == g_chSmoothLibrary.version)
            {
                LogVerbose("Opening SMOOTHED color histogram library...\n"); 
                res = colorHistogramLibraryOpen(CH_SMOOTH_LIBRARY, &g_chSmoothLibrary); 
            }
            *q = colorHistogramLibraryNaiveMatch(&g_chSmoothLibrary, p, &(f->ch), colorHistogramNaiveCompare2);
            break; 
        case EDGE_HISTOGRAM: 
            if (0 == g_chEdgeLibrary.version)
            {
                LogVerbose("Opening EDGE DETECTION color histogram library...\n"); 
                res = colorHistogramLibraryOpen(CH_EDGE_LIBRARY, &g_chEdgeLibrary); 
            }
            *q = colorHistogramLibraryNaiveMatch(&g_chEdgeLibrary, p, &(f->ch), colorHistogramEdgeCompare);
            break;            
        case OPTIMAL: 
            if (0 == g_chSmoothLibrary.version)
            {
                LogVerbose("Opening SMOOTHED color histogram library...\n"); 
                res = colorHistogramLibraryOpen(CH_SMOOTH_LIBRARY, &g_chSmoothLibrary); 
            }
            *q = colorHistogramLibraryNaiveMatch(&g_chSmoothLibrary, p, &(f->opt.ch), colorHistogramNaiveCompare2);
            if (0 == g_chEdgeLibrary.version)
            {
                LogVerbose("Opening EDGE DETECTION color histogram library...\n"); 
                res = colorHistogramLibraryOpen(CH_EDGE_LIBRARY, &g_chEdgeLibrary); 
            }
            *q = *q * colorHistogramLibraryNaiveMatch(&g_chEdgeLibrary, p, &(f->opt.ech), colorHistogramEdgeCompare);
            break;
        default: 
            LogError("Unknown feature type\n"); 
            break;
        }
    }
    else { res = INVALID_ARGUMENT; } 
    
    return res; 
}
/*******************************************************************************/
RESULT visionFeatureLibraryBestMatch(Feature* f, Pose* p)
{
    RESULT res = OK;

    /**@todo refactor these match functions?  the copy paste is a poor solution */ 
    if (f && p) 
    {
        switch (f->type)
        {
        case COLOR_HISTOGRAM:
            if (0 == g_chLibrary.version)
            { 
                LogVerbose("Opening color histogram library...\n"); 
                res = colorHistogramLibraryOpen(CH_LIBRARY, &g_chLibrary);
            }
            colorHistogramLibraryBestMatch(&g_chLibrary, p, &(f->ch), colorHistogramNaiveCompare2);
            break; 
        case SMOOTH_HISTOGRAM:
            if (0 == g_chSmoothLibrary.version)
            {
                LogVerbose("Opening SMOOTHED color histogram library...\n"); 
                res = colorHistogramLibraryOpen(CH_SMOOTH_LIBRARY, &g_chSmoothLibrary); 
            }
            colorHistogramLibraryBestMatch(&g_chSmoothLibrary, p, &(f->ch), colorHistogramNaiveCompare2);
            break; 
        case EDGE_HISTOGRAM: 
            if (0 == g_chEdgeLibrary.version)
            {
                LogVerbose("Opening EDGE DETECTION color histogram library...\n"); 
                res = colorHistogramLibraryOpen(CH_EDGE_LIBRARY, &g_chEdgeLibrary); 
            }
            colorHistogramLibraryBestMatch(&g_chEdgeLibrary, p, &(f->ch), colorHistogramEdgeCompare);
            break;            
        case OPTIMAL: 
            if (0 == g_chSmoothLibrary.version)
            {
                LogVerbose("Opening SMOOTHED color histogram library...\n"); 
                res = colorHistogramLibraryOpen(CH_SMOOTH_LIBRARY, &g_chSmoothLibrary); 
            }
            colorHistogramLibraryBestMatch(&g_chSmoothLibrary, p, &(f->opt.ch), colorHistogramNaiveCompare2);
            /** Err, whoops... the current interface here isn't conducive to the best match problem, 
                need to refactor this so that blended features can be operated on ...
            if (0 == g_chEdgeLibrary.version)
            {
                LogVerbose("Opening EDGE DETECTION color histogram library...\n"); 
                res = colorHistogramLibraryOpen(CH_EDGE_LIBRARY, &g_chEdgeLibrary); 
            }
            colorHistogramLibraryBestMatch(&g_chEdgeLibrary, p, &(f->opt.ech), colorHistogramEdgeCompare);
            */
            break;
        default: 
            LogError("Unknown feature type\n"); 
            break;
        }
    }
    else { res = INVALID_ARGUMENT; } 
    
    return res; 
}
/******************************************************************************/
void visionModelMotion(IMAGE* img, FeatureType type, Pose* p)
{
    static Feature f = {0}; 
    static IMAGE tempImg = {0}; 
    static char buffer[87 * 143 * 3] = {0}; 

    if (0 == tempImg.p) 
    { 
        tempImg.p = buffer; 
        tempImg.x = 87; 
        tempImg.y = 143; 
        tempImg.color = img->color; 
    } //ick

    if (img && img->p && p)
    {
        /*
         * Introduce noise to a copy of the sample then locate 
         * the best matched pose...
         */
        memcpy(tempImg.p, img->p, 87 * 143 * 3); 
        CHKTIME(visionGenerateNoiseFast(&tempImg)); 
        f.type = type; 
        visionFeatureGet(&tempImg, &f); 
        CHKTIME(visionFeatureLibraryBestMatch(&f, p)); 
        visionFeatureDestroy(&f); 

        /*
         * Really have no idea where within the square inches 
         * associated with the reference we are, so model the 
         * uncertainty
         */
        p->x += (int)(randN() * (float)MAP_DISPLACEMENT_INCREMENT);
        p->y += (int)(randN() * (float)MAP_DISPLACEMENT_INCREMENT);
    }
}
/******************************************************************************/
/* mean of 0, standard deviation of 6 */
signed char gaussianSample[] = 
{ 
    -4,   0,   0,   7,  -5,   0,   2,  -6,  -1,   5,   9,   6,   1,   1,   3,  -4,   
     2,  -2,   4,   7,  -5,   9,  -3,  11,   3,   0,  -3,   8,   0,  -5,  -2,  -2,  
    -6,  -1,   2,   6, -11,  -1,   0,  -6,   5,   5,   0,  -2,   3,  -5,   5,   7,  
    -4,  -9,   5,  -5,  -1,  -5,   1,  -1, -10,  -3,   6,   3,  13,  -1, -10, -11,  
     0,  -1,   0,  10,   2,   0,   5,   4,  -2,   1,   0,   9,   7,  -9,  -5,   6, 
     0,   3,  -9,  12,  -7,  -2,   3,  -4,  -9,   7,   3,  -1,  -4,  -7,  -9,  -2,
     3,   3,   2,   0,   4,  -5,   8,   0,  -7,  -4,   3,  -7,  -6,  -2,  -2,   3,
    -2,   2,  -3,  -3,  -1,  -4,   9,   0,   0,  -1,   0,  -7,  -5,  -8,   4,  -4,
    -4,   5,  -8, -10,   6,   0,   2,   6,  -8,   0,  -3,   3,  -9,  -3,   6,  -8,
     2,   3,   2,  -9,  -4,   9,   4,   0,  -7,   1,   3, -15,   6,  10,  -5,  12,
     0,  -3,  -5,   1,   0,  -3,  -4,  -3,   1,   5,  -6,   0,  14,  -3,  -4,   0,
     0,   6,   0,  -7,  -4,  -2,  -2,   0,  -4,  -4,   0,   1,   6,  15,   6,  -1,
     6,  -6,   0,  -4,  -2,  -1,   3,  -7,  -3,   0,   7,  -1,   1,   6,   7,   2,
     3,  -1,  -5, -13,  12,   0,  -1,  -2,  -8,  -5,   5,   0,   2,  -1,  -2,   0,
    -1, -14,   0,   7,  -2,   6, -12,   6,   8,   1, -10,  -1,  -7,   1,   2,  -5,
    -1,   7,  -3,   5,  -7,  -1,   0,   1,  -3,  -7,  -7,  -2,   0,   6,   8,   1,
     1,   4,   0,  -3,   7,  10, -12,  -8,   3,   4,   2,   3,   3,   5,  -2,   0, 
    -7,   0,  -4,   6,  10,   3,   6,   7,  -5,   0,  -7,   9,   5,   7,   4,  -1, 
     0,  -2,   3, -10,  -2,   2,   7,   0,  16,   6,   1,   0,   2,   6,   8,  -5,  
    -3,   2,   2,   2,   1,  -1,   7,   3,  -2,   5,  -6,  -3,  -3,   5,  -1,   4,   
     4,  -4,   4,   0,  -3,  -2,   1,   4,   2,  -5,   0,  -3,  -2,  -5,   0,   0,   
     0,   4,   5,   6,   3,   4,  -7,  14, -11,  -6,  -1,  -4,  -5,   0,   2,  10,
     5,   3,   8,  -2,  -5,   3,   4,  -3,  -2,   0,  -7,   2,  -3,   1,  -2,  -2,
    -2,  -4,  -7,  -4, -14,   0,   1,  -1,  -6,   6,   1,   0,   1,   3,   1,  -1,
    -2,  -1,   0,  -1,   0,   0, -10,  -9,   0,   7,  -3,  -6,  -7,   9,   4,   2,
     4, -11,   2, -11,   0,   3,  -7,  -1, -10,   1,  -5,   1,  -9,  13,   0,   0,
     2,   4,  -5,  -3,  -2,  -3,  -6,  -1,  -4,   2,   0,   5,  -1,   9,   4,  -7,
    -6,   0,   4,   0,   0,   6,  -4, -14,   0,   0,  -5,  -4,  -5,  -2,  -2,   0,
     4,  -6,   0,   3,  -4,  -4,   0,   5,  -9,   6,   5,   3,   0,   4,   2,   7, 
     5,   2,   2,  -2,  -3,   6,   1,   1,  -3,   2,  -2,  -7, -11,  -8,  19,   1, 
     5,  -3,   2,  -3,   3,  -2,   5,  19,   0, -10,  -6,   2,   9,   2,  -6,   8, 
     0,  -8,  -4,   0,  -4,  -6,  -5,  16,  -6,  -7,   0,  13, -10,   6,   7,  -9, 
     1,   4,   5,   1,  -1,  -3,   2,  -5,   9,   0,   5,   2,  -1,   4,  -8,   0,   
     0,   9,  -4,  -5,   0,   0,   2,   3,   9,   8,   4,  -6,  -2,   4,   1,   4,   
     0,  -1,  -6,   3,   3,  -4,  -8,   0,  -2,  -2,   3,   2,  10,   7,   4,   1,  
    -8,   0,   0,  -2,  10,   5,  -9,  -1,   5,  -2,  -1,  -8,   6,  -2, -11,  -7, 
     0,   0,  11,  -5,  -3,   3,   0,   4,   3,   5, -11,   0,  -3,   4,  11,   4,
     5,   3,  -1,   2,   0,   4,   0, -10,  -5,  19,   0,  -3,   8,   1,   0,  -3,
     9, -10,   9,   1,   0,  -2,  -5,  -4,   4,  -1,  10,   0,  14,   5, -10,   1,
     10, -2,   4,   2,   4,  -1,   5,   0,   1,   4,  -8,   7,   1,  -2,   2,  -3,
     0,   1,  -6,  -5,   0,  -2,   9,  -4,  -4,   0,   4,  -5,   5,   0,  10,   4,
     3,   0,   0,   0,  -8,   7,   0,   4,  -4,  -3,  -1,  -7,  -4,  -1, -10,  -8,
     2,  -7,  -4,   3,   2,   4,   2,   3,   3,   1,   0,   0,  -1,   1,  -6,   4,
     2,  -5,   0,   7,  -2,   2,   0,   1,  -1,  -3,   3,   5,   3,   0,  10,  12,
    -4,   3, -11,  -6,   9,   2,  -2,   7,  16,  -7,  -7,   2,   1,  -2, -11,  -2,
    -1,   0,   7,  -3,  -7,  12,   7,  -2,  -4, -13,   3,  -4,  -5, -10,   2,   0,
    -4,   2,   4,   0,  -8,   0,   9,  -4,  -8,  -3,  -3,   0,   2,   4,   1,   4,
     4,   1,  -1,   2,  12,  -5,   4,  -2,  -2,  10,  13,  -5,  -5,   2, -11,  -7,
    -11,  6,   2,  -4,   0,  -5,   1,   7,   7,   3,   0,   0,   3,   0,   2,   3,
    -10,  2,  -4,   2,  -7,   0,   5,   2,   5,   2, -10,  -4,   4,   3,   5,  11,
    -1,   1,   1,  -3,  -8,   1,   5,   5,  -3,  -2,   3,  -5,  -1,   1,  -8,   1,
     0,  -4,   1,  -2,   1,  -2,   0,   0,  -5, -11,   0,   0,   0,  -1,  10,   2,
     1,  -2,   7,   3,  -2,   5,  -4,  10,   5,   1,   8,   0,  -3,  -5,  -3,   7,
    -3, -13,  -2,   3,   3,   0,   1,  10,   0,   8,   3,   4,   0,   1,  -8,   1,
    -5,  -6,  -6,   3,   3,  17, -12,  -3,   3,   5,  -2,  -2, -16,   2,  -1,  -9,
     2,   8,   1,   3,  -2,   6,   1,   0,  -9,   7,   1,   1,   0,  -3,   1,   2,
     13,  5,   7,  -1,   0,  -2,   0,   4,   2,   0,  -7,   8,  -6,  -1,   5,  -1,
    -16,  3,  -1,   1,   5,  -9,   9,  -7,  -7,   8,   6,  -1,   0,  -3,  -3,  -3,
     5,   0,   3,   0,   9,   4,   0,  -7,   9,   0,   3,  -4,   0,  -4,   5,   2,
    -1,   4,   1,  -3,   2,  -9,   0, -14,  -6,   0,   8,   2,  -5,  -8,   6,   6,
     8, -11,   0, -11,  -2,   0, -12,  -4,   0, -16, -11,   0,  -6,  -3,  -6,   4,
    -1,   0,   3,  -6,  -1,   3,  13,   2,   6,   0, -10,   8,  -3,   7,   4,  -9,
    -4,  -4,  -2,   7,  -2,  -1, -10,   4
};
void visionGenerateNoiseFast(IMAGE* img) 
{
    if (img && img->p)
    {
        /*          
         * Add some Gaussian noise based on pregenerated data, no where
         * near as random as the implementation below, but muy fast
         */
        int i = 0;
        int n = randI() % sizeof(gaussianSample); 

        for (; i < (img->x * img->y * 3); i++)
        {
            n = (n + i) % sizeof(gaussianSample);
            img->p[i] = max(0, min(240, (int)img->p[i] + gaussianSample[n]));
        }        
    }
    else { LogError("Can't generate noise, invalid image supplied...\n"); }
}
/******************************************************************************/
/** Std deviation of Gaussian noise applied to image  */
#define NOISE_INTENSITY (6.0f)
void visionGenerateGaussianNoise(IMAGE* img) 
{
    if (img && img->p)
    {
        /*          
         * Add some Gaussian noise to the source image, eh :/ 
         */
        int i = 0;
        int n = (int)(randN() * NOISE_INTENSITY); 
        
        for (; i < (img->x * img->y * 3); i++)
        {
            //CHKTIME(img->p[i] = max(0, min(240, (int)img->p[i] + (int)(randN() * NOISE_INTENSITY))));
            img->p[i] = max(0, min(240, (int)img->p[i] + n));
        }        
    }
    else { LogError("Can't generate noise, invalid image supplied...\n"); }
}
/******************************************************************************/
void colorHistogramPrint(ColorHistogram* ch, FILE* fp)
{
    int i; 

    fprintf(fp, "  R: "); 
    for (i = 0; i < HISTOGRAM_BINS; i++) { fprintf(fp, "%d ", ch->r[i]); }
    fprintf(fp, "\n");                

    fprintf(fp, "  G: "); 
    for (i = 0; i < HISTOGRAM_BINS; i++) { fprintf(fp, "%d ", ch->g[i]); }
    fprintf(fp, "\n"); 

    fprintf(fp, "  B: "); 
    for (i = 0; i < HISTOGRAM_BINS; i++) { fprintf(fp, "%d ", ch->b[i]); }
    fprintf(fp, "\n");

    fflush(fp); 
}
/******************************************************************************/
void colorHistogramGenerate(IMAGE* img, ColorHistogram* ch)
{
    /*
     * We make histograms like the CMUCam2+ does, since we'll sometimes be matching
     * on the output of it's GH (Get Histogram) command.  
     *
     * CMUCam burps out 28 bins each with a range of 0 - 255 when a histogram 
     * is requested.   Because the pixels from the CMUCam only live in the 
     * range 16-240, we have 224 distinct values.  Over 28 bins we have 8 pixel
     * values per bin.  
     *   Bin0 . number of pixels between 16 and 23
     *   Bin1 . number of pixels between 24 and 31
     *   .
     *   Bin27 . number of pixels between 232 and 240
     * 
     * The value returned in each bin is the number of pixels in that bin divided by
     * the total number of pixels times 256 and capped at 255.
     *
     */
    int x, y, c, i; 
    div_t q;
    char value; 
    short total; 
    Histogram* h;

    memset(ch, 0, sizeof(ColorHistogram));

    LogDebug("Generating histogram for image (%d x %d)...\n", img->x, img->y);
    for (y = 0; y < img->y; ++y)
    {
        for (x = 0; x < img->x; ++x)
        {
            for (c = 0; c <= 2; ++c)
            {
                h = (0 == c) ? &ch->r : ((1 == c) ? &ch->g : &ch->b); 
                value = img->p[y * img->x * 3 + x * 3 + c]; 
                
                value = (value > 16) ? value - 16 : 0;

                q = div(value, 8); 
                if (q.quot >= HISTOGRAM_BINS)
                {
                    q.quot = 27; 
                }

                (*h)[q.quot]++;
            }
        }
    }

    total = x * y; 

    for (c = 0; c <= 2; ++c)
    {
        h = (0 == c) ? &ch->r : ((1 == c) ? &ch->g : &ch->b); 
        
        for (i = 0; i < HISTOGRAM_BINS; i++)
        {
            (*h)[i] = (*h)[i] * 256 / total;
        }
    }
}
/******************************************************************************/
RESULT colorHistogramLibraryWrite(ColorHistogramLibrary* library)
{
    RESULT res = INVALID_ARGUMENT;
    char indexFile[MAX_PATH] = {0}; 

    mkdir(library->path, S_IRWXU | S_IRWXG);
    
    strcpy(indexFile, library->path);    
    strcat(indexFile, LIBRARY_INDEX_FILE);

    FILE* fp = fopen(indexFile, "w"); 
    if (fp)
    {        
        res = IO_ERROR; 

        LogVerbose("Library ver %d @ %s, %d entries\n", library->version, indexFile, library->entries);

        if ((1 == fwrite(&library->version, sizeof(library->version), 1, fp)) && 
            (1 == fwrite(library->path,     sizeof(library->path), 1, fp))    &&    
            (1 == fwrite(&library->entries, sizeof(library->entries), 1, fp)))
        {
            if (library->entries == fwrite(library->chList, sizeof(ColorHistogramLibraryEntry), library->entries, fp))
            {
                LogVerbose("Updated histogram library (%s)\n", indexFile);
                res = OK;
            } 
            else { LogError("Failed to write histogram library contents!\n"); }
        }
        else { LogError("Failed to write histogram library header!\n"); }

        fclose(fp);
    }
    else { LogError("Failed to open historgram library file: %s\n%s\n", indexFile, strerror(errno)); }

    return res; 
}
/******************************************************************************/
RESULT colorHistogramLibraryDestroy(ColorHistogramLibrary* library)
{
    RESULT res = INVALID_ARGUMENT; 
    if (library->chList)
    {
        Log("Deallocating image library\n"); 

        free(library->chList); 
        library->chList = 0;

        res = OK; 
    }
    
    return res; 
}
/******************************************************************************/
RESULT colorHistogramLibraryCreate(char* path, ColorHistogramLibrary* chLibrary, ImageLibrary* library)
{
    RESULT res = OK; 
    unsigned entry;
    IMAGE img; 
    Pose p; 
    ColorHistogramLibraryEntry* chEntry; 
    
    chLibrary->version = COLOR_HISTOGRAM_INDEX_VERSION; 
    strcpy(chLibrary->path, path); 

    if (chLibrary->path[strlen(chLibrary->path) - 1] != '/')
    {
        strcat(chLibrary->path, "/");
    }

    chLibrary->entries = 0;

    LogVerbose("Allocating %d bytes (%d x %d entries) for histogram database\n", 
               library->entries * sizeof(ColorHistogramLibraryEntry), 
               sizeof(ColorHistogramLibraryEntry),
               library->entries); 

    chLibrary->chList = (ColorHistogramLibraryEntry*)malloc(library->entries * sizeof(ColorHistogramLibraryEntry));

    /**
     * For now save these in a fixed array and do linear searches (blech)
     *
     * @todo come up with an intelligent way of organizing these in RAM that's 
     * conducive to matching... bintree by pose?  may just want to provide 
     * another transform on top of the ch library abstraction so we don't 
     * need to rewrite the file i/o junk
     */
    for (entry = 1; !FAILED(res) && (entry <= library->entries); entry++)
    {
        memset(&img, 0, sizeof(img));
        memset(&p, 0, sizeof(p)); 

        res = imageLibraryGetEntry(library, entry, &img, &p); 
        if (!FAILED(res))
        {
            if (EMPTY != res)
            {
                LogVerbose(" Converting entry %d...\n", entry); 

                chEntry = &chLibrary->chList[chLibrary->entries++]; 
                colorHistogramGenerate(&img, &chEntry->ch);
                chEntry->p = p;

                LogVerbose("  Pose: %s\n", localizationFormatPose(&chEntry->p));
                colorHistogramPrint(&chEntry->ch, stdout); 
            }
            else { Log("Occupied position, skipping histogram creation\n"); }
        }

        if (img.p) { free(img.p); }
    }    

    if (!FAILED(res))
    {
        LogVerbose("Resizing to account for occupied entries (%d entries)\n", chLibrary->entries); 
        realloc(chLibrary->chList, chLibrary->entries * sizeof(ColorHistogramLibraryEntry)); 
 
        colorHistogramLibraryWrite(chLibrary);
        Log("Created new color histogram library @ %s.\n", path);
    }
    else 
    { 
        free(chLibrary->chList); 
        LogError("Failed to create new color histogram library @ %s!\n", path); 
    }
    
    return res;
}
/******************************************************************************/
RESULT colorHistogramLibraryOpen(const char* path, ColorHistogramLibrary* library)
{
    RESULT res = NOT_FOUND; 
    char indexFile[MAX_PATH] = {0}; 
    
    strcpy(library->path, path); 

    if (library->path[strlen(library->path) - 1] != '/')
    {
        strcat(library->path, "/");
    }

    strcpy(indexFile, library->path); 
    strcat(indexFile, LIBRARY_INDEX_FILE);

    FILE* fp = fopen(indexFile, "r"); 
    if (fp)
    {                    
        size_t bytes;

        res = IO_ERROR; 

        bytes = fread(&library->version, sizeof(library->version), 1, fp);
        if (1 == bytes)
        {
            if (LIBRARY_INDEX_VERSION == library->version)
            {
                if ((1 == fread(library->path, sizeof(library->path), 1, fp)) &&    
                    (1 == fread(&library->entries, sizeof(library->entries), 1, fp)))
                {
                    library->chList = (ColorHistogramLibraryEntry*)malloc(sizeof(ColorHistogramLibraryEntry) * library->entries); 
                    if (library->entries == fread(library->chList, sizeof(ColorHistogramLibraryEntry), library->entries, fp))
                    {
                        LogVerbose("Read histogram library %s (%d entries)\n", indexFile, library->entries);
                        res = OK; 
                    }
                    else { LogError("Failed to read color histogram data from library\n"); }
                }
                else { LogError("Failed to read library file header\n"); }   
            }
            else 
            {
                res = WRONG_VERSION; 
                LogError("Incorrect library version: %d (expected %d)\n", library->version, LIBRARY_INDEX_VERSION); 
            }
        }
	else { LogError("Failed to read library version from %s (expecting %d bytes, read %d)\n", (int)indexFile, sizeof(ImageLibrary), bytes); }

        fclose(fp);
    }
    else { LogError("Failed to open library index %s\n%s\n", (int)indexFile, strerror(errno)); }

    return res;
} 
/******************************************************************************/
float colorHistogramNaiveCompare(ColorHistogram* ch1, ColorHistogram* ch2)
{
    int i; 
    int tmp;
    int d; 
    float q; 

    /*
     * Build a value for normalizing the bin differencing that incorporates the noise
     * floor.  Since we've never seen a value higher than 128 or thereabouts out of the CMUCam
     * use that as the max, instead of 256. 
     */
    static int normalizer = 0; 

    if (!normalizer) 
    {    
        for (i = 0; i < HISTOGRAM_BINS; i++)
        {
            normalizer += chNoiseFloor.r[i] + chNoiseFloor.g[i] + chNoiseFloor.b[i];
        }

        //normalizer = HISTOGRAM_BINS * 128 * 3 - normalizer; 
        normalizer = HISTOGRAM_BINS * 32 * 3 - normalizer; 

        LogDebug(" Initialized normalizer to %d\n", normalizer); 
    }

    d = 0; 

    /*
     * Difference the bins... and return the naive similarity measure
     */
    for (i = 0; i < HISTOGRAM_BINS; i++)
    {
        d += abs(ch1->r[i] - ch2->r[i]);
        d += abs(ch1->g[i] - ch2->g[i]);
        d += abs(ch1->b[i] - ch2->b[i]);
    }

    q = max(1.0f - (float)d / normalizer, 0);
    LogDebug(" Naive match quality: %.5f\n", q); 
    
    return q; 
}
/******************************************************************************/
float colorHistogramNaiveCompare2(ColorHistogram* ch1, ColorHistogram* ch2)
{
    int i; 
    int tmp;
    int d,s; 
    float q; 

    /*
     * Difference the bins... and return the naive similarity measure
     */
    d = 0; 
    s = 0; 

    for (i = 0; i < HISTOGRAM_BINS; i++)
    {
        s += max(abs(ch1->r[i] - ch2->r[i]) - chNoiseFloor.r[i], 0);
        s += max(abs(ch1->g[i] - ch2->g[i]) - chNoiseFloor.g[i], 0);
        s += max(abs(ch1->b[i] - ch2->b[i]) - chNoiseFloor.b[i], 0);
    }

    q = max(1.0f - (float)s / (3 * 28 *8), 0); 

#if CFG_SQUARE_QUALITY
    q *= q; 
#endif

    LogDebug(" Naive2 match quality: %.5f\n", q);

    return q; 
}
/******************************************************************************/
const int EDGE_BIN_THRESHOLD = 5;
float colorHistogramEdgeCompare(ColorHistogram* ch1, ColorHistogram* ch2)
{
    int i, s, t; 
    float q; 

    /*
     * Difference the bins, omitting the those that represent insignificant
     * edges, and return the similarity measure
     */
    s = 0; 
    t = 0; 

    for (i = EDGE_BIN_THRESHOLD; i < HISTOGRAM_BINS; i++)
    {
        s += abs(ch1->r[i] - ch2->r[i]); 
        s += abs(ch1->g[i] - ch2->g[i]);    
        s += abs(ch1->b[i] - ch2->b[i]); 

        t += ch1->r[i] + ch2->r[i]; 
        t += ch1->g[i] + ch2->g[i];
        t += ch1->b[i] + ch2->b[i];
    }

    q = max(1.0f - (float)s / ((float)t / 2), 0); 

#if CFG_SQUARE_QUALITY
    q *= q; 
#endif

    LogDebug(" Edge match quality: %.5f\n", q); 
    
    return q; 
}
/******************************************************************************/
float colorHistogramLibraryNaiveMatch(ColorHistogramLibrary* library, Pose* p, ColorHistogram* ch, chCompareFn fn)
{
    /*
     * Incredibly naive matching implementation... find the closest reference & do 
     * some simple differencing on the histogram bins
     */
    int i, j; 
    int difference;
    float q = 0.0f;
    BOOL matched = FALSE; 

    LogDebug("Matching histogram for pose %s.\n", localizationFormatPose(p));           
    
    if (library && p) 
    {
        for (i = 0; !matched && (i <= library->entries - 8); i+= 8)
        {
            if ((abs(library->chList[i].p.x - p->x) <= (MAP_DISPLACEMENT_INCREMENT / 2)) && 
                (abs(library->chList[i].p.y - p->y) <= (MAP_DISPLACEMENT_INCREMENT / 2)))
            {
                for (j = 0; !matched && (j < 8); j++)
                {
                    if (abs(library->chList[i + j].p.theta - p->theta) <= (MAP_ANGLE_INCREMENT / 2))
                    {
                        q = fn(&(library->chList[i + j].ch), ch); 

                        LogDebug("  Correlating %s (%d.img):\n", localizationFormatPose(&(library->chList[i + j].p)), i + j + 1);
                        //colorHistogramPrint(&(library->chList[i + j].ch), stdout);
                        //LogVerbose("   to sample:\n"); 
                        //colorHistogramPrint(ch, stdout); 
                        LogDebug("   yielded: %f\n", q);

                        matched = TRUE; 
                    }
                }
            }
        }
    }
    else { LogError("Invalid arguments passed to naiveMatch\n"); }

    if (!matched) { LogDebug(" No match found\n"); } 

    return q; 
}
/******************************************************************************/
float colorHistogramLibraryAreaMatch(ColorHistogramLibrary* library, Pose* p, ColorHistogram* ch, chCompareFn fn)
{
    int i, j, D;
    float Q = 0;
    float q[4] = {0.0f};
    int d[4] = {0}; 
    int matched = 0; 

    LogDebug("Matching histogram for pose %s.\n", localizationFormatPose(p));
               
    /*
     * Record the closest references (4 at most when using the map increment as an
     * inclusion radius
     */
    for (i = 0; i < library->entries; i += 8)
    {
        D = (int)sqrt(pow(library->chList[i].p.x - p->x, 2) + pow(library->chList[i].p.y - p->y, 2));

        if (D < MAP_DISPLACEMENT_INCREMENT)
        {
            /*
             * Something within a reasonable distance of this reference... find the 
             * angle that fits best
             */
            for (j = 0; j < 8; j++)
            {
                if (abs(library->chList[i + j].p.theta - p->theta) <= (MAP_ANGLE_INCREMENT / 2))
                {
                    q[matched] = fn(&(library->chList[i + j].ch), ch); 
                    d[matched] = D;

                    //LogVerbose("  Correlating %s (%d.img):\n", localizationFormatPose(&(library->chList[i + j].p)), i + j + 1);
                    //LogVerbose("   yielded (%d): %f\n", matched, q[matched]);
                    //LogVerbose(" %d\n", i + j + 1);
                    
                    matched++; 
                    break; // omg weak
                }
            }
        }
    }
    
    /*
     * Create a single quality with contributions from each of the reference positions.  
     * The actual contribution for each is proportional to its distance from the sample
     * pose.
     */    
    if (1 == matched) 
    {    
        Q = q[0]; 
    }
    else if (matched > 1)
    {
        int n = 0; 

        for (i = 0; i < matched; i++) { n += (MAP_DISPLACEMENT_INCREMENT - d[i]); }
        
        for (i = 0; i < matched; i++) 
        { 
            Q += q[i] * (float)d[i] / n;
        }
    }
    else { LogDebug(" No match found\n"); } 
    
    return Q; 
} 
/******************************************************************************/
void colorHistogramLibraryBestMatch(ColorHistogramLibrary* library, Pose* p, ColorHistogram* ch, chCompareFn fn)
{
    int i; 
    int index; 
    float q = 0.0f;
    float best = 0.0f; 

    LogDebug("Locating best match...\n"); 
    
    if (library && p && ch && fn) 
    {
        for (i = 0; i < library->entries; i++)
        {
            q = fn(&(library->chList[i].ch), ch);

            LogDebug("  Correlation for pose %s (%d.img) yielded: %f\n", 
                       localizationFormatPose(&(library->chList[i].p)), 
                       i + 1,
                       q);

            if (q > best) 
            {
                best = q; 
                *p = library->chList[i].p; 
                index = i; 
            } 
        }
    }
    else { LogError("Invalid arguments passed to bestMatch\n"); }

    LogDebug("Best match, pose:  %s (%d.img) q=%f.\n", localizationFormatPose(p), index + 1, best); 
}
