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
#include <avr/interrupt.h>
#include "Hardware.h" // must be included before QD.h and others
#include "QD.h"
#include "encoder.h"
#include "Timer.h"
#include "Log.h"
#include "../gumstix/common.h"

/**
 * @addtogroup Encoders
 * {
 */

/**@todo figure out how it is that these encoders are returning the right values
 without any special handling for one side (should be returning negative counts)*/

/*
 * Setup the necessary declarations for the quadrature decode (see QD.h)
 * The four wheels are defined as EncoderXY_ ... where 
 *    X = R (Rear)  | F (Front)
 *    Y = R (Right) | L (Left)
 * 
 * Note these use all of port C
 *
 * To invert the count direction, flip the A/B pins
 */
#define  EncoderRL_A_PIN  PINC
#define  EncoderRL_B_PIN  PINC
#define  EncoderRL_A_BIT  0
#define  EncoderRL_B_BIT  1
volatile QD_Counter_t    EncoderRL_Count;
         QD_State_t      EncoderRL_PrevState;

#define  EncoderRR_A_PIN  PINC
#define  EncoderRR_B_PIN  PINC
#define  EncoderRR_A_BIT  3
#define  EncoderRR_B_BIT  2
volatile QD_Counter_t    EncoderRR_Count;
         QD_State_t      EncoderRR_PrevState;

/*
 * woops.  got the front motors backwards, for now just inputs.  oh and somehow only the rear
 * motor on the left side is reading backwards... i have no idea how this happened.  possibly 
 * the encoder leads are hooked up wrong from the factory
 */
#define  EncoderFL_A_PIN  PINC
#define  EncoderFL_B_PIN  PINC
#define  EncoderFL_A_BIT  6
#define  EncoderFL_B_BIT  7
volatile QD_Counter_t    EncoderFL_Count;
         QD_State_t      EncoderFL_PrevState;

#define  EncoderFR_A_PIN  PINC
#define  EncoderFR_B_PIN  PINC
#define  EncoderFR_A_BIT  5
#define  EncoderFR_B_BIT  4
volatile QD_Counter_t    EncoderFR_Count;
         QD_State_t      EncoderFR_PrevState;

/** ***************************************************************************
 * timer 2 interrupt subroutine, updates the counts on each encoder
 */
ISR( TIMER2_OVF_vect )
{
    
#if !(CFG_REAR_ENCODERS_ONLY)
    QD_Update(EncoderFL);
    QD_Update(EncoderFR);
#endif
    QD_Update(EncoderRL);
    QD_Update(EncoderRR);
    
    /**@todo  we've empirically determined that updating all four counters at 
     62,500Hz doesn't fly (tho < 4 does!!).  this interrupt occurs when timer/counter2 == ocr2...  
     which is every 256 counts @ 2MHz - so 7812.5Hz.  too slow, force the 
     interrupt to occur 2 - ~6 times faster than it would otherwise waiting for 
     tcnt2 to match by setting the value at every interrupt here...

     oops, setting this didn't have the desired effect.  at 0xe0 there should 
     only be 20 counts per ocr2 match, effectively driving interrupts at 62,500hz, 
     expected the RS to be unresponsive, but it comes back just fine... soo WTF?
    */
    //TCNT2 = 0xe0; 
}
/******************************************************************************/
void encoderInit(void)
{
    /* 
     * The encoders we're using are on the motor shaft, not the output shaft (axle).
     * The .pdf on these motors say they'll run the output shaft to 175 rpm, 
     * but the lynxmotion comment on the website says the GHM-04 motor under 
     * load will run only run to 7500 rpm (150 shaft rpm at a 50:1 reduction). 
     * The encoder wheels have 480 counts.  So that's up to 7500 * 480 / 60s = 
     * 60000 ticks per second.  In theory an update frequency of 60KHz (1s/60000 
     * ~= 0.00001666 = 16.67us) would be sufficient to guarantee we'd catch every
     * one of these ticks.  But in practice there may be some jitter and whatnot.  
     * I'd feel safer running a bit faster... but settle for now to setup 
     * Timer2 to overflow about 62500 times per second (16MHz / 256 = 62.5 kHz).  
     *
     * Argle.  Setting this equal to the clock frequency causes the robostix to
     * become unresponsive.  I suspect that firing this interrupt once every 256
     * ticks is a bit too fast... leave it at 8 (fires 7812.5 times a second) 
     * and see how bad things are.  Consult gs and avr lists for thoughts on 
     * working around this...  Turns out this is no problem if we're only updating
     * one counter.  But 4 appears to eat enough cycles to kill the i2c bus comms.
     * This sucks. 
     */

    /**
     * @bug  For now just run two encoders, we can't afford to sacrifice the accuracy... 
     * but fake four to isolate changes should we get all four back up proper.  Note also
     * that the front left motor is a little sluggish when compared to the rest... so we 
     * use the rear wheels when only measuring two to prevent that front left motor from 
     * being overrepresented
     */
#if (CFG_REAR_ENCODERS_ONLY)
    TCCR2 = TIMER2_CLOCK_SEL_DIV_1;
#else
    TCCR2 = TIMER2_CLOCK_SEL_DIV_8;
#endif

    TIMSK |= ( 1 << TOIE2 );

#if !(CFG_REAR_ENCODERS_ONLY)
    QD_SetCount(EncoderFL, 0);
    QD_SetCount(EncoderFR, 0);
#endif
    QD_SetCount(EncoderRL, 0);
    QD_SetCount(EncoderRR, 0);

    LOGBUF0("Encoder API initialized.\n"); 
}
/******************************************************************************/
void encoderSetPos(MOTOR_ID motor, int32_t count)
{
    LOGBUF2("Setting encoder position on motor(s) %x to %d\n", motor, count); 

    {
        int16_t h, l; 
        h = GETHIWORD(count); 
        l = GETLOWORD(count); 
        LOGBUF4(" ->%.2x %.2x %.2x %.2x\n", GETHIBYTE(h), GETLOBYTE(h), GETHIBYTE(l), GETLOWORD(l)); 
    }

    if (motor & FRONT_LEFT)
    {
#if (CFG_REAR_ENCODERS_ONLY)
        QD_SetCount(EncoderRL, count);
#else 
        QD_SetCount(EncoderFL, count);
#endif
    }
    if (motor & FRONT_RIGHT)
    {
#if (CFG_REAR_ENCODERS_ONLY)
        QD_SetCount(EncoderRR, count);
#else
        QD_SetCount(EncoderFR, count);
#endif
    }
    if (motor & REAR_LEFT) 
    {
        QD_SetCount(EncoderRL, count);
    }
    if (motor & REAR_RIGHT) 
    {
        QD_SetCount(EncoderRR, count);
    }

}
/******************************************************************************/
int32_t encoderGetPos(MOTOR_ID motor)
{
    int32_t count = 0; 

    if (motor & FRONT_LEFT)
    {
#if (CFG_REAR_ENCODERS_ONLY)
        count = QD_Count(EncoderRL);
#else
        count = QD_Count(EncoderFL);
#endif
    }
    else if (motor & FRONT_RIGHT)
    {
#if (CFG_REAR_ENCODERS_ONLY)
        count = QD_Count(EncoderRR);
#else
        count = QD_Count(EncoderFR);
#endif
    }
    else if (motor & REAR_LEFT) 
    {
        count = QD_Count(EncoderRL);
    }
    else if (motor & REAR_RIGHT) 
    {
        count = QD_Count(EncoderRR);
    }
    else 
    {
        LOGBUF0("Invalid encoder position requested\n");
    }

    LOGBUF2("Read encoder position on motor %x: %d\n", motor, count); 
 
    {
        int16_t h, l; 
        h = GETHIWORD(count); 
        l = GETLOWORD(count); 
        LOGBUF4(" ->%.2x %.2x %.2x %.2x\n", GETHIBYTE(h), GETLOBYTE(h), GETHIBYTE(l), GETLOWORD(l)); 
    }

    return count; 
}
/** @} */
