#!/bin/bash
#
# build_bmc64.sh - clones (or updates) randyrossi/bmc64 (default tag v5.7.0)
# into third_party/bmc64/, applies RPIMultiEmu's Pi 4 dual-xHCI patches
# (GeeekPi DeskPi Lite DP-0009 2 front USB 2.0 ports), compiles the cycle-exact
# Raspberry Pi 4 C64 kernel (kernel8-rpi4.img -> kernel8.img), and stages
# BMC64's SD card assets in build/bmc64/.
#
# Usage:
#   ./build_bmc64.sh [--ref TAG_OR_BRANCH] [--out DIR] [--skip-patches] [--skip-update]
#

set -euo pipefail

SRC_DIR=$(cd "$(dirname "$0")" && pwd)
BMC64_REPO="${BMC64_REPO:-https://github.com/randyrossi/bmc64.git}"
BMC64_REF="${BMC64_REF:-v5.7.0}"
BMC64_SRC="$SRC_DIR/third_party/bmc64"
OUT_DIR="$SRC_DIR/build/bmc64"
SKIP_PATCHES=0
SKIP_UPDATE=0

while [ "$#" -gt 0 ]
do
    case "$1" in
        --ref)          BMC64_REF="$2"; shift 2 ;;
        --out)          OUT_DIR="$2"; shift 2 ;;
        --skip-patches) SKIP_PATCHES=1; shift ;;
        --skip-update)  SKIP_UPDATE=1; shift ;;
        *) echo "Usage: $0 [--ref TAG_OR_BRANCH] [--out DIR] [--skip-patches] [--skip-update]" >&2; exit 1 ;;
    esac
done

# Reuse RPIMultiEmu's pinned aarch64-none-elf toolchain (same 15.2.rel1 release as BMC64).
source "$SRC_DIR/get_gnu_toolchain.sh"
export BMC64_AARCH=64
export BMC64_TOOLCHAIN_HOME="$AARCH64_HOME"

if [ ! -d "$BMC64_SRC/.git" ]
then
    echo "Cloning $BMC64_REPO ($BMC64_REF)..."
    rm -rf "$BMC64_SRC"
    git clone --branch "$BMC64_REF" --depth 1 "$BMC64_REPO" "$BMC64_SRC"
elif [ "$SKIP_UPDATE" -eq 0 ]
then
    echo "Updating $BMC64_SRC to $BMC64_REF..."
    git -C "$BMC64_SRC" fetch --depth 1 origin "$BMC64_REF"
    git -C "$BMC64_SRC" checkout -f FETCH_HEAD
fi

echo "Initializing BMC64 submodules..."
git -C "$BMC64_SRC" submodule update --init --depth 1 \
    third_party/circle-stdlib third_party/libpng
git -C "$BMC64_SRC/third_party/circle-stdlib" submodule update --init --depth 1 \
    libs/circle libs/circle-newlib libs/mbedtls
git -C "$BMC64_SRC/third_party/circle-stdlib/libs/circle" submodule update --init --depth 1 \
    addon/wlan/hostap

if [ "$SKIP_PATCHES" -eq 0 ]
then
    echo "Applying Pi 4 dual-xHCI patches to BMC64..."
    git -C "$BMC64_SRC" reset -q --hard HEAD
    git -C "$BMC64_SRC" clean -q -fd -- src/patches/circle_pi4_dual_xhci_patch.diff
    cp "$SRC_DIR/src/patches/circle_pi4_dual_xhci_patch.diff" \
       "$BMC64_SRC/src/patches/circle_pi4_dual_xhci_patch.diff"
    patch -d "$BMC64_SRC" -p1 < "$SRC_DIR/src/patches/bmc64_pi4_dual_xhci_patch.diff"
fi

echo "=============================================================="
echo "BUILDING BMC64 C64 for Raspberry Pi 4 (ref: $BMC64_REF, dual-xHCI)"
echo "=============================================================="
BUILD_ARGS=(pi4)
if [ "$SKIP_PATCHES" -eq 1 ]
then
    BUILD_ARGS+=(--skip-patches)
fi
(cd "$BMC64_SRC" && BMC64_C64_ONLY=1 ./make_all.sh "${BUILD_ARGS[@]}")

if [ ! -s "$BMC64_SRC/kernel8-rpi4.img" ]
then
    echo "BMC64 build did not produce kernel8-rpi4.img" >&2
    exit 1
fi

rm -rf "$OUT_DIR"
mkdir -p "$OUT_DIR/C64" "$OUT_DIR/licenses"
cp "$BMC64_SRC/kernel8-rpi4.img" "$OUT_DIR/kernel8.img"
[ -f "$BMC64_SRC/sdcard/machines.txt" ] && cp "$BMC64_SRC/sdcard/machines.txt" "$OUT_DIR/"
if [ -d "$BMC64_SRC/sdcard/c64" ]
then
    cp -r "$BMC64_SRC/sdcard/c64/." "$OUT_DIR/C64/"
fi
if [ -d "$BMC64_SRC/sdcard/licenses" ]
then
    cp -r "$BMC64_SRC/sdcard/licenses/." "$OUT_DIR/licenses/"
fi
[ -f "$BMC64_SRC/LICENSE" ] && cp "$BMC64_SRC/LICENSE" "$OUT_DIR/licenses/BMC64-LICENSE.txt"
[ -f "$BMC64_SRC/third_party/vice/vice/COPYING" ] && cp "$BMC64_SRC/third_party/vice/vice/COPYING" "$OUT_DIR/licenses/VICE-COPYING.txt"

echo "Staged BMC64 Raspberry Pi 4 (dual-xHCI) files in $OUT_DIR"
