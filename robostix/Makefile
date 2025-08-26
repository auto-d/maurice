###########################################################################
#
# 
#
###########################################################################

TARGET	= main

COMMON_OBJS = Crc8.o 
COMMON_OBJS += QD.o 
COMMON_OBJS += Timer.o 
COMMON_OBJS += UART.o 
COMMON_OBJS += Hardware.o 
#COMMON_OBJS += Log.o 
COMMON_OBJS += motor.o 
COMMON_OBJS += encoder.o 
COMMON_OBJS += serial.o 
COMMON_OBJS += i2c-slave-boot.o
COMMON_OBJS += i2c-slave.o
COMMON_OBJS += memcpy_EP.o

all: svn-version.h

include Rules.mk
include	svn-version.mk

