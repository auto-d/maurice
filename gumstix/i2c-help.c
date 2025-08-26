#include <fcntl.h>
#include <errno.h>
#include "Config.h"

/**
 * @addtogroup Utility
 * @{
 */

const char *g_i2cDevName = "/dev/i2c-0";
/******************************************************************************/
void i2cOpen(int* i2cDev)
{
    if (!*i2cDev)
    {
        *i2cDev = open(g_i2cDevName, O_RDWR);
        if (*i2cDev >= 0)
        {
            I2cSetSlaveAddress(*i2cDev, 0x0b, CFG_I2C_USE_CRC);
        }
        else { printf("Error opening I2C device '%s': %s\n", g_i2cDevName, strerror(errno)); }
    }
}
/******************************************************************************/
void i2cClose(int* i2cDev)
{
    if (*i2cDev)
    {
        close(*i2cDev); 
        *i2cDev = 0; 
    }
}

/** @} */
