/*****************************************************************************
 *
 *   This program is free software; you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation; either version 2 of the License, or
 *   (at your option) any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *   GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *   along with this program; if not, write to the Free Software
 *   Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 *
 *****************************************************************************/
#include "Hardware.h"
#include "motor.h"
#include "Timer.h"
#include "Log.h"
#include "../gumstix/common.h"

/**
 * @addtogroup Motors
 * @{
 */

/**
 * PMW pins (see Timer.h)
 * 
 * @note my molex connectors are too fat to sit adjacent, hence we skip the B pin
 */
#define PWM_1 3A
#define PWM_2 3C
/**@}*/

#define PWM__( ocr, reg )     TIMER_ ## ocr ## _ ## reg
#define PWM_( ocr, reg )      PWM__( ocr, reg )
#define PWM( num, reg )       PWM_( PWM_ ## num, reg )

/**
 * Incrementing pulse width test program yields the following juicy tidbits
 * 
 * 940  <- pegged forward
 * ...
 * 1180 <- begin slowing down
 * ...
 * 1450  <- full stop
 * ...
 * 1530 <- start speeding up
 * ...
 * 1850 <- pegged reverse
 * ...
 * 2080 <- cuts off
 *
 * So... 1000-2000 looks like a nice range
 */

/******************************************************************************/
void motorSetSpeed(int8_t speed, uint8_t motor)
{
    /*
     * "nominal" servo pulses are between 1 ms and 2 ms (1000 usec and 2000 usec)
     * Some servos have a wider range... (Dave Hylands' sample code uses a
     * 500 - 2500 usec range). We've empirically determined our min and 
     * max to be ~1000 and 2000 us respectively.  
     *
     * The "nominal" formula would be:
     *
     *  pulse = ( speed / 255 ) * (pulse_max - pulse_min) + pulse_min;
     *
     * Since we're using integer arithmetic, we need to rearrange things:
     *
     *  pulse = ( speed * 1000 ) / 255 + 1000
     *
     * However, speed * 1000 exceeds 16 bits. 1000 / 255 is close enough to 4
     * for our purposes, so we rewrite it to get:
     *
     *  pulse = ( speed * 4 ) + 1000
     *
     * The actual range of this formula is 1000 - 2020
     *
     * Since we accept a signed uint8 here, we need to slide the scale into the 
     * positive for this to work, hence the 0x7f 
     *
     * We then need to multiply the pulse in usec by 2, since our timer 
     * runs with 1/2 usec ticks.
     *
     * Note the OCR3x registers are double buffered so we can set them at any 
     * time.
     *
     * Ah, and note ... the motor banks have different ideas about what 'forward'
     * is.  So we invert the direction on one of them to ensure we don't do circles
     * when the client wants to move in a straight line (and vice versa).  We've 
     * empirically determined that the left bank is the confused one. 
     */
    uint16_t pulse;
    
    if (motor & LEFT) { speed *= -1; } 

    pulse = (((uint8_t)(speed + 0x7f) * 4u ) + 1000u) * 2u;

    LOGBUF4("Setting motor speed for bank(s) %x to %d (%.2x%.2x/2us pulse)\n", 
            motor, speed, GETHIBYTE(pulse), GETLOBYTE(pulse)); 

    if (motor & RIGHT) 
    {
        PWM(1, OCR) = pulse;
    }
    
    if (motor & LEFT) 
    {
        PWM(2, OCR) = pulse;
    }
}
/******************************************************************************/
void motorInit(void)
{
    /*
     * Our ATMega128 runs at 16MHz, if we run Timer 3 (a 16 bit timer) at 2 MHz 
     * (divide by 8 prescalar) then it will overflow every 32.768 msec which is 
     * suitable for driving R/C servos.
     * 
     * We use WGM mode 14, fast PWM with the TOP value supplied by ICR3.
     * We use COM mode 2, which causes the OC3x pin to be cleared on a match
     * with OCR3x and set when the timer reaches TOP.  
     *
     * With TOP set to 40,000, we get 40,000 1/2 usec (2Mhz^-1) counts or about 
     * 20 msec between pulses (50 Hz) which is a suitable pulse rate for R/C 
     * servos.  The Scorpion motor controller expects to be driven by an R/C 
     * receiver and is consequently pleased to digest pulses at 50Hz.
     */
    ICR3 = 40000u;

    motorSetSpeed(0, LEFT | RIGHT);

    TCNT3 = 0;

    /*
     * Set the WGM mode & prescalar
     */
    TCCR3A = ( 1 << WGM31 ) | ( 0 << WGM30 );
    TCCR3B = ( 1 << WGM33 )  | ( 1 << WGM32 ) | TIMER3_CLOCK_SEL_DIV_8;

    /*
     * Set the servo pins to COM mode 2 (COM_1 = 1, COM_0 = 0)
     * This causes the OCR pin to fall which the counter reaches the value
     * stored in the OCR register and causes the OCR pin to rise when the 
     * counter reaches TOP (gets reset to zero).
     */
    PWM( 1, TCCRA ) |= ( 1 << PWM( 1, COM_1 ));
    PWM( 2, TCCRA ) |= ( 1 << PWM( 2, COM_1 ));
                 
    /*
     * Set the servo pins to be outputs
     */
    PWM( 1, DDR ) |= PWM( 1, MASK );
    PWM( 2, DDR ) |= PWM( 2, MASK ); 

    LOGBUF0("Motor API initialized.\n"); 
}
/** @} */
