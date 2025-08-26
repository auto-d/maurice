#if !defined (CONFIG_H)
#define CONFIG_H

#define CFG_I2C_USE_CRC     1
#define CFG_LOG_TO_BUFFER   0
#define CFG_LOG_ENABLED     1
#define I2C_LOG_ENABLED     0
#define CFG_CRC8BLOCK       1

#define CFG_PROFILE         1
#define CFG_RESAMPLE        1
#define CFG_SENSOR_RESAMPLE 1
#define USE_RNGS
#define CFG_RECORD_IMAGES   0
#define CFG_SQUARE_QUALITY  0
/*
 * 10 bytes x 2 (for update maneuver) = 20 B per particle 
 * So
 * 1,000     ~= 20KB
 * 10,000    ~= 200KB
 * 100,000   ~= 2MB
 * 1,000,000 ~= 20MB
 *
 * Currently running with 64MB RAM
 */
#define NUM_PARTICLES       1000

#endif 
