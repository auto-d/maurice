/**
 * @file
 * 
 * @brief Random API stuffs
 */
#ifndef _RAND_H_
#define _RAND_H_

/**
 * @addtogroup Utility
 * @{
 */

#define RAND1  (rand() & 0x00000001)
#define RAND8  (uint8_t)(rand() & 0x000000ff)
#define RAND16 (uint16_t)(rand() & 0x0000ffff)

/**
 * Natural log
 */
#define _E_ 2.71828183f
#define ln(d) (log(d)/log(_E_))

/**
 * Initialize rand API, call first plz
 */
void randInit();
/**
 * Random number from a uniform distribution [0...2^31 - 1]
 */
int randI();
/**
 * Random number from a uniform distribution [0...1]
 */
float randF();
/**
 * Random number from a normal distribution, mean = 0, stdev = 1
 */
float randN();

/** @} */
#endif


