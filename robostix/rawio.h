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
#if !defined(RAWIO_H_INCLUDED)
#define RAWIO_H_INCLUDED

#define NUM_PORTS   7

// Fake out ports that don't exist

#if !defined( PORTA )
#define PORTA   PORTB
#define DDRA    DDRB
#define PINA    PINB
#endif

#if !defined( PORTE )
#define PORTE   PORTB
#define DDRE    DDRB
#define PINE    PINB
#endif

#if !defined( PORTF )
#define PORTF   PORTB
#define DDRF    DDRB
#define PINF    PINB
#endif

#if !defined( PORTG )
#define PORTG   PORTB
#define DDRG    DDRB
#define PING    PINB
#endif

volatile uint8_t *gPORT[ NUM_PORTS ] =
{
    &PORTA, &PORTB, &PORTC, &PORTD, &PORTE, &PORTF, &PORTG
};

volatile uint8_t *gDDR[ NUM_PORTS ] =
{
    &DDRA, &DDRB, &DDRC, &DDRD, &DDRE, &DDRF, &DDRG
};

volatile uint8_t *gPIN[ NUM_PORTS ] =
{
    &PINA, &PINB, &PINC, &PIND, &PINE, &PINF, &PING
};

#endif
