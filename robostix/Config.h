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
#if !defined( CONFIG_H )
#define CONFIG_H

#define CFG_CPU_CLOCK               16000000L

#define CFG_USE_UART0               1
#define CFG_UART0_RX_BUFFER_SIZE    128
#define CFG_UART0_TX_BUFFER_SIZE    128

#if defined _DEBUG
  #warning ** [ DEBUG build ] **********************************************************
  #define CFG_LOG_ENABLED             1
  #define CFG_LOG_TO_BUFFER           1
  #define CFG_LOG_NUM_BUFFER_ENTRIES  128
  #define CFG_LOG_EXTRA_PARAMS        1

#else
  #define CFG_LOG_ENABLED             0
  #define CFG_LOG_TO_BUFFER           0
  #define LOGINIT(...)
  #define LOGBUF0(...)
  #define LOGBUF1(...)
  #define LOGBUF2(...)
  #define LOGBUF3(...)
  #define LOGBUF4(...)
#endif

#define CFG_LOG_I2C_PACKETS

#define CFG_USE_ADC                 1

#define CFG_I2C_USE_CRC             1
#define CFG_CRC8BLOCK               1 //?

#define CFG_I2C_MASTER_USE_BOOTLOADER   1

#define CFG_QD_COUNTER_TYPE     int32_t

#define CFG_REAR_ENCODERS_ONLY     1

#endif  // CONFIG_H


