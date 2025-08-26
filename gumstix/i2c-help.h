/**
 * @file
 * 
 * @brief local i2c helper stuff
 *
 * @ingroup Utility
 */

#if !defined (I2C_H_INCLUDED)
#define I2C_H_INCLUDED

/** ****************************************************************************
 * Open the I2C driver 
 */
void i2cOpen(int* i2cDev);
/** ****************************************************************************
 * Close the I2C driver
 */
void i2cClose(int* i2cDev);
#endif
