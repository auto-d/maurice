######################################################################
# Linux makefile for robot jibbah jabbah!  I pity da fool!
######################################################################

# Standard error dump...
errors = ./err

CC = gcc

# Assembler Options:
#   --register-prefix-optional: avoid adding a % in front of
#     register name (%a0-%a7,%d0-%d7)
#   -pic: generate position independent code
#   --bitwise-or: do not treat `|' as a comment character
ASFLAGS = --bitwise-or -pic --register-prefix-optional

# Linker Options:
#   -lm: Link in math library
#   -lm: Link in pthreads library
#   --embedded-relocs: Generate embedded relocs
#   --cref: Output cross reference table
LDFLAGS = -lm -lpthread --embedded-relocs

# C Compiler Options:
# other gcc options...
# @todo sort out debug/release configurations
#CFLAGS    = -Wall -O3 -DLINUX -DNDEBUG -I. 
CFLAGS    = -Wall -O0 -DLINUX -DDEBUG -g -I.

# This is a way to automatically find the main source code 
# and its dependencies, suppress if not needed.
EXE = maurice
OBJ = $(addsuffix .o,$(basename $(shell ls *.c 2>$(errors))))
INC = $(addsuffix .o,$(basename $(shell ls *.h 2>$(errors))))



# Pseudo target executed when no args are present
all: $(EXE)
	@echo Compilation done
	@rm $(errors)

# Makes object files (make knows already that in order to create a .o
# file, it must use cc -c on the corresponding .c files)
$(EXE): $(OBJ)
	$(CC) $(LDFLAGS) $(OBJ) -o $(EXE)

# Duh!  Pseudo target for deleting intermediates
clean:
	@echo Cleaning...
	@rm -f $(errors) 2>/dev/null
	@rm -f $(OBJ) 2>/dev/null
	@rm -f $(EXE) 2>/dev/null
