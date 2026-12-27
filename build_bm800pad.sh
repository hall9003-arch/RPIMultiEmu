#!/bin/bash
#
# build_bm800pad.sh - clones (or updates) hall9003-arch/BM800Pad (main branch)
# into third_party/bm800pad/, builds its Raspberry Pi 4 (bm800rpi4) kernel and
# SD card assets (including GeeekPi DeskPi Lite front USB support) from source,
# and stages them in build/bm800pad/.
#
# Usage:
#   ./build_bm800pad.sh [--branch BRANCH] [--out DIR] [--skip-patches] [--skip-update]
#

set -euo pipefail

SRC_DIR=$(cd "$(dirname "$0")" && pwd)
BM800PAD_REPO="${BM800PAD_REPO:-https://github.com/hall9003-arch/BM800Pad.git}"
BM800PAD_BRANCH="${BM800PAD_BRANCH:-main}"
BM800PAD_SRC="$SRC_DIR/third_party/bm800pad"
OUT_DIR="$SRC_DIR/build/bm800pad"
SKIP_PATCHES=0
SKIP_UPDATE=0

while [ "$#" -gt 0 ]
do
    case "$1" in
        --branch)       BM800PAD_BRANCH="$2"; shift 2 ;;
        --out)          OUT_DIR="$2"; shift 2 ;;
        --skip-patches) SKIP_PATCHES=1; shift ;;
        --skip-update)  SKIP_UPDATE=1; shift ;;
        *) echo "Usage: $0 [--branch BRANCH] [--out DIR] [--skip-patches] [--skip-update]" >&2; exit 1 ;;
    esac
done

# Reuse RPIMultiEmu's pinned aarch64-none-elf toolchain (same 15.2.rel1 release as BM800Pad).
source "$SRC_DIR/get_gnu_toolchain.sh"

if [ ! -d "$BM800PAD_SRC/.git" ]
then
    echo "Cloning $BM800PAD_REPO (branch $BM800PAD_BRANCH)..."
    rm -rf "$BM800PAD_SRC"
    git clone --branch "$BM800PAD_BRANCH" --depth 1 "$BM800PAD_REPO" "$BM800PAD_SRC"
elif [ "$SKIP_UPDATE" -eq 0 ]
then
    echo "Updating $BM800PAD_SRC to $BM800PAD_BRANCH..."
    git -C "$BM800PAD_SRC" fetch --depth 1 origin "$BM800PAD_BRANCH"
    git -C "$BM800PAD_SRC" checkout -B "$BM800PAD_BRANCH" FETCH_HEAD
fi

echo "Initializing BM800Pad submodules..."
git -C "$BM800PAD_SRC" submodule update --init --depth 1 \
    third_party/atari800 third_party/circle-stdlib third_party/libpng
git -C "$BM800PAD_SRC/third_party/circle-stdlib" submodule update --init --depth 1 \
    libs/circle libs/circle-newlib libs/mbedtls
git -C "$BM800PAD_SRC/third_party/circle-stdlib/libs/circle" submodule update --init --depth 1 \
    addon/wlan/hostap

BUILD_ARGS=(--skip-tests)
if [ "$SKIP_PATCHES" -eq 1 ]
then
    BUILD_ARGS+=(--skip-patches)
fi

echo "=============================================================="
echo "BUILDING BM800Pad for Raspberry Pi 4 (bm800rpi4, branch: $BM800PAD_BRANCH)"
echo "=============================================================="
(cd "$BM800PAD_SRC" && ./build_sdcard.sh bm800rpi4 "${BUILD_ARGS[@]}")

if [ ! -s "$BM800PAD_SRC/build/bm800rpi4/kernel8-rpi4.img" ]
then
    echo "BM800Pad build did not produce build/bm800rpi4/kernel8-rpi4.img" >&2
    exit 1
fi

rm -rf "$OUT_DIR"
mkdir -p "$OUT_DIR"
cp -r "$BM800PAD_SRC/build/bm800rpi4/." "$OUT_DIR/"

echo "Staged BM800Pad Raspberry Pi 4 files in $OUT_DIR"
