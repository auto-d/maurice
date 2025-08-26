############################################################################
#
#	Makefile for gumstix stuff, eh! :p 
#
#############################################################################

#
# Standard error dump...
#
errors = ./err

ifeq ($(DEBUG),y)
	CFLAGS += -O -g		# -O is need to expand inlines
else
	CFLAGS += -O2
endif

TARGET	= maurice

PWD     := $(shell pwd)

GUMSTIX_BUILDROOT	= $(PWD)/../../gumstix-buildroot
BUILD_ARM		= $(wildcard $(GUMSTIX_BUILDROOT)/build_arm*)
KERNELDIR 		?= $(wildcard $(BUILD_ARM)/linux-*)
CROSS_COMPILE		= $(patsubst %gcc, %, $(wildcard $(BUILD_ARM)/staging_dir/bin/arm-linux-uclibc*-gcc))
COMMON                  = common
SHARED                  = ../robostix/shared

TARGET_ARCH=-Os -march=armv5te -mtune=xscale -Wa,-mcpu=xscale
CC = $(CROSS_COMPILE)gcc

CPPFLAGS += -I . -I $(COMMON) -I $(SHARED)
CPPFLAGS += -DGUMSTIX

# LDFLAGS += -L somedir
LDFLAGS += -lm --embedded-relocs

LDLIBS += -lpthread

.PHONY: all

all:	depend $(TARGET)

#
# You can change the $(TARGET).c if that's not your main file and you can
# add additional .o files to the end of the line
#

SRCS 	= $(shell ls *.c 2>$(errors)) \
	$(COMMON)/i2c-api.c		\
	$(COMMON)/i2c-io-api.c	\
	$(COMMON)/AvrInfo.c		\
	$(COMMON)/BootLoader-api.c\
	$(SHARED)/Crc8.c			\
	$(SHARED)/DumpMem.c		\
	$(SHARED)/Log.c

OBJS	= $(SRCS:.c=.o)

$(TARGET) : $(OBJS)
	    $(CC) $(LDFLAGS) $(LDLIBS) $(OBJS) -o $(TARGET)
clean:
	rm -rf $(OBJS) core .depend $(TARGET)

depend .depend dep:
	$(CC) $(CFLAGS) $(CPPFLAGS) -M $(SRCS) > .depend

ifeq (.depend,$(wildcard .depend))
include .depend
endif
