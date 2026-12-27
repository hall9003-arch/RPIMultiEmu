#
# Makefile for the RPIMultiEmu BM7800 (Atari 7800) kernel image (Raspberry Pi 5, 64-bit).
#
# Run ./make_all.sh once first; it fetches/builds circle-stdlib and compiles
# all RPIMultiEmu Pi 5 kernels (including bm7800-rpi5.img).
# ./build_sdcard.sh stages the complete 6-system SD card in build/sdcard/.
#

ROOT := $(CURDIR)

ifeq ($(wildcard third_party/circle-stdlib/Config.mk),)
$(error circle-stdlib is not configured. Run ./make_all.sh first)
endif

include third_party/circle-stdlib/Config.mk
include $(CIRCLEHOME)/Config.mk

ifneq ($(RASPPI),5)
$(error RPIMultiEmu supports Raspberry Pi 5 only (RASPPI=$(RASPPI)))
endif

RPIMULTIEMU_VERSION ?= $(shell sh tools/version.sh --semver)
RPIMULTIEMU_GIT ?= $(shell sh tools/version.sh --git)

TARGET ?= bm7800-rpi5

PRO_DIR := third_party/prosystem
include src/port/bm7800.mk

BUILD := build
PRO_OBJS := $(addprefix $(BUILD)/prosystem/,$(PROSYSTEM_CORE_SRCS:.c=.o))
PRO_LIB := $(BUILD)/libprosystem.a
.DEFAULT_GOAL :=

OBJS = src/main.o src/kernel.o src/logging.o src/options.o src/gamepad_profiles.o \
       src/port/platform.o src/port/input.o src/port/osd.o src/port/fswrap.o \
       src/sdcard/sd_fs_fatfs.o src/sdcard/sd_fs_file.o \
       src/av/video.o src/av/sound.o src/av/hdmisound.o src/av/scaler.o \
       src/kms/common/filter.o src/kms/common/modes.o \
       src/kms/pi5/dlist.o src/kms/pi5/hvs.o src/kms/pi5/display.o \
       src/kms/pi5/phy.o src/kms/pi5/modeset.o \
       src/pi45/board.o src/pi45/fan.o \
       src/v3d/gpu.o src/v3d/draw.o src/v3d/crt.o src/v3d/shaders.o

# Smooth scaling and the ARM CRT fallback benefit heavily from -O3 auto-vectorization.
src/av/scaler.o: OPTIMIZE = -O3

include $(CIRCLEHOME)/Rules.mk

INCLUDE := $(CIRCLE_STDLIB_INCLUDES) $(INCLUDE) -I $(CIRCLEHOME)/addon/fatfs

# See src/port/fswrap.c
LDFLAGS += --wrap=stat

VERSION_DEFINES = -DRPIMULTIEMU_VERSION=\"$(RPIMULTIEMU_VERSION)\" \
                  -DRPIMULTIEMU_GIT=\"$(RPIMULTIEMU_GIT)\"
CFLAGS += $(VERSION_DEFINES)
CPPFLAGS += $(VERSION_DEFINES)

# Port C files include ProSystem headers.
src/port/%.o src/port/%.d: CFLAGS += -I src/port -I $(PRO_DIR)/core -I $(PRO_DIR)/bupboop

# ProSystem + BupBoop core compiled into build/libprosystem.a.
PRO_CFLAGS = -I $(PRO_DIR)/core -I $(PRO_DIR)/bupboop -O3 -w

$(BUILD)/prosystem/%.o: $(PRO_DIR)/%.c
	@mkdir -p $(dir $@)
	@echo "  CC    $<"
	@$(CC) $(CFLAGS) $(PRO_CFLAGS) $(C_STANDARD) -c -o $@ $<

$(PRO_LIB): $(PRO_OBJS)
	@echo "  AR    $@"
	@rm -f $@
	@$(AR) cr $@ $(PRO_OBJS)

$(TARGET).img: $(PRO_LIB)

LIBS := $(PRO_LIB) \
	$(CIRCLE_STDLIB_INSTALL_DIR)/lib/libm.a \
	$(CIRCLE_STDLIB_INSTALL_DIR)/lib/libc.a \
	$(CIRCLE_STDLIB_INSTALL_DIR)/lib/libcirclenewlib.a \
	$(CIRCLEHOME)/addon/SDCard/libsdcard.a \
	$(CIRCLEHOME)/lib/usb/libusb.a \
	$(CIRCLEHOME)/lib/input/libinput.a \
	$(CIRCLEHOME)/addon/fatfs/libfatfs.a \
	$(CIRCLEHOME)/lib/fs/libfs.a \
	$(CIRCLEHOME)/lib/sound/libsound.a \
	$(CIRCLEHOME)/lib/sched/libsched.a \
	$(CIRCLEHOME)/lib/libcircle.a

EXTRACLEAN += $(OBJS) src/*.o src/*.d src/port/*.d src/sdcard/*.d \
              src/av/*.o src/av/*.d src/kms/common/*.o src/kms/common/*.d \
              src/kms/pi5/*.o src/kms/pi5/*.d src/v3d/*.o src/v3d/*.d \
              src/pi45/*.o src/pi45/*.d bm7800-rpi5.*

.PHONY: distclean

distclean: clean
	rm -rf $(BUILD)

-include $(DEPS)
