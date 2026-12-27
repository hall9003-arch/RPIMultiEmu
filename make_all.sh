#!/bin/bash
#
# make_all.sh - builds circle-stdlib (Circle + newlib + fatfs), Circle's Pi 4
# ARM stub (armstub8-rpi4.bin), and all in-repo RPIMultiEmu bare-metal kernels
# for Raspberry Pi 4 (64-bit) with GeeekPi DeskPi Lite dual-xHCI front USB:
#   - bm7800-rpi4.img       (Atari 7800 ProSystem)
#   - bootmenu-rpi4.img     (RPIMultiEmu 6-system Boot Menu)
#   - bmcoleco-rpi4.img     (ColecoVision / Gearcoleco)
#   - bm2600pad-rpi4.img    (Atari 2600 VCS / Stella + 4-Paddle)
#   - fbneofullpad-rpi4.img (FinalBurn Neo Full + 4-Paddle)
#
#   ./make_all.sh [--skip-patches]
#

set -euo pipefail

SRC_DIR=$(cd "$(dirname "$0")" && pwd)
CIRCLE_STDLIB=$SRC_DIR/third_party/circle-stdlib
CIRCLE_HOME=$CIRCLE_STDLIB/libs/circle

SKIP_PATCHES=0

for arg in "$@"
do
    case "$arg" in
        pi4) ;;
        --skip-patches) SKIP_PATCHES=1 ;;
        *) echo "Usage: $0 [--skip-patches]" >&2; exit 1 ;;
    esac
done

RASPI=4
BM7800=bm7800-rpi4
BOOTMENU=bootmenu-rpi4
COLECO=bmcoleco-rpi4
A2600=bm2600pad-rpi4
FBNEOFULLPAD=fbneofullpad-rpi4

if [ ! -f "$SRC_DIR/sdcard/config.txt" ]
then
    echo "Must be run from the RPIMultiEmu root directory." >&2
    exit 1
fi

for tool in make patch makeinfo git
do
    if ! command -v "$tool" >/dev/null 2>&1
    then
        echo "Missing $tool. On Debian/Ubuntu: sudo apt-get install build-essential texinfo git" >&2
        exit 1
    fi
done

BUILT_FOR=$(sed -n 's/^RASPPI = //p' "$CIRCLE_HOME/Config.mk" 2>/dev/null || true)
if [ -n "$BUILT_FOR" ] && [ "$BUILT_FOR" != "$RASPI" ]
then
    echo "circle-stdlib is built for Pi $BUILT_FOR. Run ./clean_all.sh first." >&2
    exit 1
fi

source "$SRC_DIR/get_gnu_toolchain.sh"

# Fetch circle-stdlib v21 (Circle Step51.1.1) either via git submodule or direct clone.
if [ ! -f "$CIRCLE_HOME/Rules.mk" ]
then
    echo "Fetching circle-stdlib (v21)..."
    if [ -d "$SRC_DIR/.git" ] && git -C "$SRC_DIR" submodule status third_party/circle-stdlib >/dev/null 2>&1
    then
        git -C "$SRC_DIR" submodule update --init third_party/circle-stdlib
    elif [ ! -f "$CIRCLE_STDLIB/configure" ]
    then
        rm -rf "$CIRCLE_STDLIB"
        git clone --branch v21 --depth 1 https://github.com/smuehlst/circle-stdlib "$CIRCLE_STDLIB"
    fi
    git -C "$CIRCLE_STDLIB" submodule update --init --depth 1 libs/circle libs/circle-newlib
    git -C "$CIRCLE_HOME" submodule update --init --depth 1 addon/wlan/hostap
fi

echo "=============================================================="
echo "APPLY PATCHES"
echo "=============================================================="
if [ "$SKIP_PATCHES" = "1" ]
then
    echo "Skipping patches"
else
    cd "$CIRCLE_HOME"
    git reset -q --hard HEAD
    git clean -q -fd
    for p in "$SRC_DIR"/src/patches/circle_*.diff
    do
        echo "  $(basename "$p")"
        patch -s -p1 < "$p"
    done
fi

echo "=============================================================="
echo "BUILD CIRCLE-STDLIB for Raspberry Pi $RASPI (64-bit)"
echo "=============================================================="
cd "$CIRCLE_STDLIB"
find . -name config.cache -delete
./configure --raspberrypi=$RASPI --kernel-max-size 256 -p aarch64-none-elf-
make -C libs/circle clean >/dev/null 2>&1 || true
make -j"$(nproc)"

echo "=============================================================="
echo "BUILD ADDONS (fatfs)"
echo "=============================================================="
make -C "$CIRCLE_HOME/addon/fatfs" -j"$(nproc)"

echo "=============================================================="
echo "BUILD ARMSTUB (armstub8-rpi4.bin)"
echo "=============================================================="
make -C "$CIRCLE_HOME/boot" armstub64

echo "=============================================================="
echo "BUILD BM7800 (${BM7800}.img)"
echo "=============================================================="
cd "$SRC_DIR"
make clean >/dev/null
rm -f "${BM7800}.img" "${BM7800}.elf" "${BM7800}.lst" "${BM7800}.map"
make TARGET="$BM7800" -j"$(nproc)"

echo "=============================================================="
echo "BUILD BOOT MENU (${BOOTMENU}.img)"
echo "=============================================================="
rm -f src/bootmenu/*.o src/bootmenu/*.d "${BOOTMENU}.img" "${BOOTMENU}.elf" "${BOOTMENU}.lst" "${BOOTMENU}.map"
make -f Makefile.bootmenu TARGET="$BOOTMENU" -j"$(nproc)"

echo "=============================================================="
echo "BUILD BMCOLECO (${COLECO}.img)"
echo "=============================================================="
rm -f src/coleco/*.o src/coleco/*.d build/coleco/kernel.o build/coleco/logging.o "${COLECO}.img" "${COLECO}.elf" "${COLECO}.lst" "${COLECO}.map"
make -f Makefile.coleco TARGET="$COLECO" -j"$(nproc)"

echo "=============================================================="
echo "BUILD BM2600Pad (${A2600}.img)"
echo "=============================================================="
rm -f src/a2600/*.o src/a2600/*.d build/a2600/kernel.o build/a2600/logging.o "${A2600}.img" "${A2600}.elf" "${A2600}.lst" "${A2600}.map"
make -f Makefile.a2600 TARGET="$A2600" -j"$(nproc)"

echo "=============================================================="
echo "BUILD FBNEOFULLPAD (${FBNEOFULLPAD}.img)"
echo "=============================================================="
"$SRC_DIR/get_fbneo.sh"
rm -f src/fbneofullpad/*.o src/fbneofullpad/*.d build/fbneofullpad/kernel.o build/fbneofullpad/logging.o "${FBNEOFULLPAD}.img" "${FBNEOFULLPAD}.elf" "${FBNEOFULLPAD}.lst" "${FBNEOFULLPAD}.map"
make -f Makefile.fbneofullpad TARGET="$FBNEOFULLPAD" -j"$(nproc)"
FBNEOFULLPAD_END_HEX=$(aarch64-none-elf-nm -n "${FBNEOFULLPAD}.elf" | awk '$3 == "_end" { print $1; exit }')
FBNEOFULLPAD_IMG_BYTES=$(wc -c < "${FBNEOFULLPAD}.img")
echo "  ${FBNEOFULLPAD}.img: ${FBNEOFULLPAD_IMG_BYTES} bytes, _end=0x${FBNEOFULLPAD_END_HEX} (limit 0x10080000)"
if [ -n "$FBNEOFULLPAD_END_HEX" ] && [ $((0x$FBNEOFULLPAD_END_HEX)) -gt $((0x10080000)) ]
then
    echo "ERROR: ${FBNEOFULLPAD}.elf _end (0x${FBNEOFULLPAD_END_HEX}) exceeds MEM_KERNEL_END (0x10080000)!" >&2
    exit 1
fi

echo
echo "Built ${BM7800}.img, ${BOOTMENU}.img, ${COLECO}.img, ${A2600}.img, ${FBNEOFULLPAD}.img, and armstub8-rpi4.bin for Raspberry Pi 4"
