# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      play.mk
#       Purpose :   Builds play, which gets into programs by itself, and the same with checks on memory.
#       Date :      29th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************

ROOT = $(abspath ../../..)
C = $(ROOT)/source/components
PARTS = $(wildcard $(C)/zx81/src/*.c) $(C)/../shared/parts/z80-spectrum/src/z80.c $(C)/../shared/systems/archive/src/inflate.c $(ROOT)/source/zx81/input.c
FLAGS = -Wall -Werror -DRUNTIME -DDEBUG -DROM_DIRECTORY='"$(ROOT)/build/roms/sinclair-zx81"' $(addprefix -I,$(wildcard $(C)/*/include)) $(addprefix -I,$(wildcard $(C)/../shared/systems/*/include)) -I$(C)/../shared/parts/z80-spectrum/include -I$(C)/include \
	-I$(ROOT)/source/zx81 -I$(ROOT)/source/shared/runtime/include
NEEDS = play.c play.mk $(PARTS) $(wildcard $(C)/*/include/*.h)

all: $(ROOT)/build/play $(ROOT)/build/play-checked

$(ROOT)/build/play: $(NEEDS)
	mkdir -p $(ROOT)/build
	$(CC) -O2 $(FLAGS) -o $@ play.c $(PARTS) -lpthread -lm

$(ROOT)/build/play-checked: $(NEEDS)
	mkdir -p $(ROOT)/build
	$(CC) -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all $(FLAGS) -o $@ play.c $(PARTS) -lpthread -lm
