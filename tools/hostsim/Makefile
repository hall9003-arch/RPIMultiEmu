#
# PC unit tests for RPIMultiEmu:
#   - bm7800_test:       BM7800 ProSystem A78/Bankset/XM core + input + OSD + Boot Menu
#   - bm2600pad_test:    BM2600Pad Stella core + UART3 4-paddle bridge + GPIO auto-detect + OSD
#   - fbneofullpad_test: FBNeoFullPad GPIO/4-paddle input + auto-detect + OSD + per-game configs
#

ROOT := ../..
PRO  := $(ROOT)/third_party/prosystem
STELLA_DIR := $(ROOT)/third_party/stella
include $(ROOT)/src/a2600/stella.mk

CC  ?= cc
CXX ?= c++

CFLAGS := -std=gnu99 -Wall -Wextra -Wno-unused-parameter -O2 \
          -I$(ROOT)/src -I$(ROOT)/src/port -I$(PRO)/core -I$(PRO)/bupboop \
          -DRPIMULTIEMU_VERSION=\"0.1.0\" -DRPIMULTIEMU_GIT=\"test\"

CORE_SRCS := \
	$(PRO)/core/Bios.c \
	$(PRO)/core/BupChip.c \
	$(PRO)/core/Cartridge.c \
	$(PRO)/core/Database.c \
	$(PRO)/core/Hash.c \
	$(PRO)/core/Maria.c \
	$(PRO)/core/Memory.c \
	$(PRO)/core/Palette.c \
	$(PRO)/core/Pokey.c \
	$(PRO)/core/ProSystem.c \
	$(PRO)/core/Region.c \
	$(PRO)/core/Riot.c \
	$(PRO)/core/Sally.c \
	$(PRO)/core/Tia.c \
	$(PRO)/bupboop/coretone/channel.c \
	$(PRO)/bupboop/coretone/coretone.c \
	$(PRO)/bupboop/coretone/music.c \
	$(PRO)/bupboop/coretone/sample.c

TEST_SRCS := \
	bm7800_test.c \
	$(ROOT)/src/port/input.c \
	$(ROOT)/src/port/osd.c \
	$(ROOT)/src/bootmenu/bootmenu_config.c

STELLA_INCLUDES := \
	-I$(STELLA_DIR)/compat \
	-I$(STELLA_DIR)/stubs \
	-I$(STELLA_DIR)/src \
	-I$(STELLA_DIR)/src/emucore \
	-I$(STELLA_DIR)/src/common \
	-I$(STELLA_DIR)/src/gui

BM26_DEFS := \
	-DRPIMULTIEMU_VERSION=\"0.1.0\" \
	-DRPIMULTIEMU_GIT=\"test\" \
	-DBM2600PAD_VERSION=\"0.1.0\" \
	-DBM2600PAD_GIT=\"test\" \
	-D__LIBRETRO__ \
	-DTHUMB_SUPPORT

STELLA_CFLAGS   := -O2 -w $(BM26_DEFS) $(STELLA_INCLUDES)
STELLA_CXXFLAGS := -std=gnu++14 -O2 -w -fno-strict-overflow $(BM26_DEFS) $(STELLA_INCLUDES)
BM26_CXXFLAGS   := -std=gnu++14 -Wall -Wextra -Wno-unused-parameter -O2 \
                   $(BM26_DEFS) -I$(ROOT)/src -I$(ROOT)/src/a2600 $(STELLA_INCLUDES)

OBJDIR := obj
STELLA_C_OBJS   := $(addprefix $(OBJDIR)/st/,$(STELLA_C_SRCS:.c=.o))
STELLA_CXX_OBJS := $(addprefix $(OBJDIR)/st/,$(STELLA_CXX_SRCS:.cxx=.o))
BM26_APP_OBJS   := \
	$(OBJDIR)/bm2600pad_test.o \
	$(OBJDIR)/input.o \
	$(OBJDIR)/osd.o \
	$(OBJDIR)/gamepad_profiles.o

FBNPAD_CXXFLAGS := -std=gnu++14 -Wall -Wextra -Wno-unused-parameter -O2 \
                   -DRPIMULTIEMU_VERSION=\"0.1.0\" -DRPIMULTIEMU_GIT=\"test\" \
                   -DFBNEOFULLPAD_VERSION=\"0.1.0\" -DFBNEOFULLPAD_GIT=\"test\" \
                   -I. -I$(ROOT)/src -I$(ROOT)/src/fbneofullpad

FBNPAD_OBJS := \
	$(OBJDIR)/fbneofullpad/fbneofullpad_test.o \
	$(OBJDIR)/fbneofullpad/input.o \
	$(OBJDIR)/fbneofullpad/osd.o \
	$(OBJDIR)/fbneofullpad/gamecfg.o \
	$(OBJDIR)/fbneofullpad/gamepad_profiles.o

all: bm7800_test bm2600pad_test fbneofullpad_test

bm7800_test: $(TEST_SRCS) $(CORE_SRCS)
	$(CC) $(CFLAGS) -o $@ $(TEST_SRCS) $(CORE_SRCS) -lm

$(OBJDIR)/st/%.o: $(STELLA_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(STELLA_CFLAGS) -c -o $@ $<

$(OBJDIR)/st/%.o: $(STELLA_DIR)/%.cxx
	@mkdir -p $(dir $@)
	$(CXX) $(STELLA_CXXFLAGS) -c -o $@ $<

$(OBJDIR)/bm2600pad_test.o: bm2600pad_test.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(BM26_CXXFLAGS) -c -o $@ $<

$(OBJDIR)/input.o: $(ROOT)/src/a2600/input.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(BM26_CXXFLAGS) -c -o $@ $<

$(OBJDIR)/osd.o: $(ROOT)/src/a2600/osd.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(BM26_CXXFLAGS) -c -o $@ $<

$(OBJDIR)/gamepad_profiles.o: $(ROOT)/src/gamepad_profiles.c $(ROOT)/src/gamepad_profiles.h
	@mkdir -p $(dir $@)
	$(CC) -std=gnu99 -Wall -Wextra -Wno-unused-parameter -O2 -I$(ROOT)/src -c -o $@ $<

bm2600pad_test: $(BM26_APP_OBJS) $(STELLA_C_OBJS) $(STELLA_CXX_OBJS)
	$(CXX) -o $@ $(BM26_APP_OBJS) $(STELLA_C_OBJS) $(STELLA_CXX_OBJS) -lm

$(OBJDIR)/fbneofullpad/fbneofullpad_test.o: fbneofullpad_test.cpp libretro.h
	@mkdir -p $(dir $@)
	$(CXX) $(FBNPAD_CXXFLAGS) -c -o $@ $<

$(OBJDIR)/fbneofullpad/input.o: $(ROOT)/src/fbneofullpad/input.cpp libretro.h
	@mkdir -p $(dir $@)
	$(CXX) $(FBNPAD_CXXFLAGS) -c -o $@ $<

$(OBJDIR)/fbneofullpad/osd.o: $(ROOT)/src/fbneofullpad/osd.cpp libretro.h
	@mkdir -p $(dir $@)
	$(CXX) $(FBNPAD_CXXFLAGS) -c -o $@ $<

$(OBJDIR)/fbneofullpad/gamecfg.o: $(ROOT)/src/fbneofullpad/gamecfg.cpp $(ROOT)/src/fbneofullpad/gamecfg.h
	@mkdir -p $(dir $@)
	$(CXX) $(FBNPAD_CXXFLAGS) -c -o $@ $<

$(OBJDIR)/fbneofullpad/gamepad_profiles.o: $(ROOT)/src/gamepad_profiles.c $(ROOT)/src/gamepad_profiles.h
	@mkdir -p $(dir $@)
	$(CC) -std=gnu99 -Wall -Wextra -Wno-unused-parameter -O2 -I$(ROOT)/src -c -o $@ $<

fbneofullpad_test: $(FBNPAD_OBJS)
	$(CXX) -o $@ $(FBNPAD_OBJS) -lm

test: bm7800_test bm2600pad_test fbneofullpad_test
	./bm7800_test
	./bm2600pad_test
	./fbneofullpad_test

clean:
	rm -rf $(OBJDIR) bm7800_test bm2600pad_test fbneofullpad_test

.PHONY: all test clean
