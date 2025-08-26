/**
 * @file
 *
 * @brief Contains the definitions used to communicate with the Robostix program
 */
#if !defined (RS_COMMANDS_H_INCLUDED)
#define RS_COMMANDS_H_INCLUDED

#include "shared/i2c-io.h" /* Leverage DH's existing raw I/O defs */
#include "motor.h"
#include "BootLoader.h"

/**
 * @addtogroup Robostix
 * @{
 */

/** 
 * Robostix command description. note this must fit into a uint8 
 */
typedef enum
{
    // 
    ASYNC_POLL, 

    // Preserve DH's raw I/O routines, but prefer non I2C_IO_xxx nomenclature
    GET_INFO            = I2C_IO_GET_INFO,
    GET_GPIO            = I2C_IO_GET_GPIO,
    SET_GPIO            = I2C_IO_SET_GPIO,
    GET_GPIO_DIR        = I2C_IO_GET_GPIO_DIR,
    SET_GPIO_DIR        = I2C_IO_SET_GPIO_DIR,
    GET_ADC             = I2C_IO_GET_ADC,
    READ_REG_8          = I2C_IO_READ_REG_8,
    READ_REG_16         = I2C_IO_READ_REG_16,
    WRITE_REG_8         = I2C_IO_WRITE_REG_8,
    WRITE_REG_16        = I2C_IO_WRITE_REG_16,

    // Odometry
    ENCODER_GET_POS, 
    ENCODER_SET_POS, 

    // Motors
    MOTOR_SET_SPEED, 

    // Debug
    DEBUG_SET_LOGGING,    

    // Add above plz, note this should not exceed ~B0 as this is where the 
    // bootloader commands live...
    RS_COMMAND_COUNT,
    RS_BL_BASE = BL_REG_READ_DATA
} RS_COMMAND;

/*
 * Pack the structs on the gumstix so we can pass them to the robostix, which 
 * aligns on 16-bit boundary (as it's a 16-bit architecture)
 * 
 * @bug the mailing list sez there can be problems on the ARM when accessing 
 * 4 byte struct members on non 4 byte alignments, this packing can cause this
 * situation to arrive.  fix is either to get the right version of the GS buildroot
 * that fixes up alignment ...or not to use 4 byte members 
 *
 * @note based on tests, i'm not seeing the compiler pack these like i'm requesting
 * e.g. sizeof(EncoderGetPosResponse_t) is still reporting 4.  maybe it's packing 
 * them properly but still allocates on a 4 byte boundary?  i don't know.  revisit this.
 *
 * @bug i'm forging ahead here in the face of aforementioned issues, this needs to 
 * be revisited. for now we'll ensure the structs aren't interpreted differently on
 * the two architectures by eyeballing and testing. aka hack.
 */
#if !defined(AVR)
#pragma pack (push, 2)
#endif

/***/
typedef struct 
{
    uint8_t id; 
} EncoderGetPos_t;
/***/
typedef struct
{
    int32_t pos; 
} EncoderGetPosResponse_t;

/***/
typedef struct 
{
    uint8_t id; 
    uint8_t pad; /*< due to struct packing issue as mentioned above*/  
    int32_t pos; 
} EncoderSetPos_t;
/***/
typedef struct 
{
    uint8_t id; 
    int8_t  speed; 
} MotorSetSpeed_t;

#if !defined(AVR)
#pragma pack (pop)
#endif

/** @} */

#endif
