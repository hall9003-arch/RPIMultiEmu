#!/bin/bash
#
# build_sdcard.sh - runs PC tests, compiles the in-repo RPIMultiEmu kernels
# for Raspberry Pi 4 (with GeeekPi DeskPi Lite front USB support), and stages
# a ready-to-copy 6-system bare-metal FAT32 SD card image in build/sdcard/:
#   1. Atari 7800 ProSystem   (BM7800)       -> /atari7800/{bios,roms,states}
#   2. Atari 800XL / XE/5200  (BM800Pad)     -> /atari800/{ROM,disks,programs,carts,tapes,states}
#   3. Commodore 64           (BMC64)        -> /C64/{bios,disks,carts,tapes,prg,snapshots}
#   4. ColecoVision           (BMColeco)     -> /coleco/{bios,roms,states}
#   5. Atari 2600 VCS         (BM2600Pad)    -> /atari2600/{roms,states}
#   6. FinalBurn Neo Full+Pad (FBNeoFullPad) -> /fbneofullpad/{bios,roms,states,saves,configs}
#
# Usage:
#   ./build_sdcard.sh [--kernels-only] [--from-kernels DIR]
#                     [--bm800pad-dir DIR] [--bm800pad-zip FILE]
#                     [--bmc64-dir DIR] [--bmc64-zip FILE] [--out DIR]
#                     [--skip-patches] [--skip-tests]
#

set -euo pipefail

SRC_DIR=$(cd "$(dirname "$0")" && pwd)
BUILD_DIR="$SRC_DIR/build"
CIRCLE_CONFIG="$SRC_DIR/third_party/circle-stdlib/libs/circle/Config.mk"
KERNELS_ONLY=0
KERNELS_DIR=""
BM800PAD_DIR=""
BM800PAD_ZIP=""
BMC64_DIR=""
BMC64_ZIP=""
OUT_DIR="$BUILD_DIR/sdcard"
SKIP_PATCHES=0
SKIP_TESTS=0

while [ "$#" -gt 0 ]
do
    case "$1" in
        --kernels-only) KERNELS_ONLY=1; shift ;;
        --from-kernels) KERNELS_DIR="$2"; shift 2 ;;
        --bm800pad-dir) BM800PAD_DIR="$2"; shift 2 ;;
        --bm800pad-zip) BM800PAD_ZIP="$2"; shift 2 ;;
        --bmc64-dir)    BMC64_DIR="$2"; shift 2 ;;
        --bmc64-zip)    BMC64_ZIP="$2"; shift 2 ;;
        --out)          OUT_DIR="$2"; shift 2 ;;
        --skip-patches) SKIP_PATCHES=1; shift ;;
        --skip-tests)   SKIP_TESTS=1; shift ;;
        *) echo "Usage: $0 [--kernels-only] [--from-kernels DIR] [--bm800pad-dir DIR] [--bm800pad-zip FILE] [--bmc64-dir DIR] [--bmc64-zip FILE] [--out DIR] [--skip-patches] [--skip-tests]" >&2; exit 1 ;;
    esac
done

cd "$SRC_DIR"

built_raspi() {
    sed -n 's/^RASPPI = //p' "$CIRCLE_CONFIG" 2>/dev/null || true
}

if [ "$SKIP_TESTS" -eq 0 ]
then
    echo "=============================================================="
    echo "RUNNING PC TESTS"
    echo "=============================================================="
    "$SRC_DIR/tools/hostsim/run_tests.sh"
    "$SRC_DIR/tools/pi4kms/run_tests.sh"
    "$SRC_DIR/tools/pi4scaler/run_tests.sh"
fi

IN_REPO_KERNELS=(
    "bootmenu-rpi4.img"
    "bm7800-rpi4.img"
    "bmcoleco-rpi4.img"
    "bm2600pad-rpi4.img"
    "fbneofullpad-rpi4.img"
)
ARMSTUB_SRC="$SRC_DIR/third_party/circle-stdlib/libs/circle/boot/armstub8-rpi4.bin"

if [ -z "$KERNELS_DIR" ]
then
    KERNELS_DIR="$BUILD_DIR/kernels"
    echo "=============================================================="
    echo "BUILDING RPIMultiEmu Pi 4 KERNELS"
    echo "=============================================================="
    if [ "$SKIP_PATCHES" -eq 1 ] && [ "$(built_raspi)" = "4" ]
    then
        source "$SRC_DIR/get_gnu_toolchain.sh"
        if [ ! -s "$ARMSTUB_SRC" ]
        then
            make -C "$SRC_DIR/third_party/circle-stdlib/libs/circle/boot" armstub64
        fi
        make TARGET="bm7800-rpi4" -j"$(nproc)"
        make -f Makefile.bootmenu TARGET="bootmenu-rpi4" -j"$(nproc)"
        make -f Makefile.coleco TARGET="bmcoleco-rpi4" -j"$(nproc)"
        make -f Makefile.a2600 TARGET="bm2600pad-rpi4" -j"$(nproc)"
        "$SRC_DIR/get_fbneo.sh"
        make -f Makefile.fbneofullpad TARGET="fbneofullpad-rpi4" -j"$(nproc)"
        FBNEOFULLPAD_END_HEX=$(aarch64-none-elf-nm -n "fbneofullpad-rpi4.elf" | awk '$3 == "_end" { print $1; exit }')
        FBNEOFULLPAD_IMG_BYTES=$(wc -c < "fbneofullpad-rpi4.img")
        echo "  fbneofullpad-rpi4.img: ${FBNEOFULLPAD_IMG_BYTES} bytes, _end=0x${FBNEOFULLPAD_END_HEX} (limit 0x10080000)"
        if [ -n "$FBNEOFULLPAD_END_HEX" ] && [ $((0x$FBNEOFULLPAD_END_HEX)) -gt $((0x10080000)) ]
        then
            echo "ERROR: fbneofullpad-rpi4.elf _end (0x${FBNEOFULLPAD_END_HEX}) exceeds MEM_KERNEL_END (0x10080000)!" >&2
            exit 1
        fi
    else
        ./clean_all.sh --keep-sdcard
        if [ "$SKIP_PATCHES" -eq 1 ]
        then
            ./make_all.sh --skip-patches
        else
            ./make_all.sh
        fi
    fi

    rm -rf "$KERNELS_DIR"
    mkdir -p "$KERNELS_DIR"
    for k in "${IN_REPO_KERNELS[@]}"
    do
        if [ ! -s "$SRC_DIR/$k" ]
        then
            echo "Expected kernel was not created: $k" >&2
            exit 1
        fi
        cp "$SRC_DIR/$k" "$KERNELS_DIR/"
    done
    if [ ! -s "$ARMSTUB_SRC" ]
    then
        echo "Expected ARM stub was not created: $ARMSTUB_SRC" >&2
        exit 1
    fi
    cp "$ARMSTUB_SRC" "$KERNELS_DIR/armstub8-rpi4.bin"

    if [ "$KERNELS_ONLY" -eq 1 ]
    then
        echo "Staged RPIMultiEmu Pi 4 kernels and armstub8-rpi4.bin in $KERNELS_DIR ($(sh tools/version.sh))"
        exit 0
    fi
fi

fetch_latest_zip() {
    local repo="$1"
    local cache_sub="$2"
    local pattern="$3"
    local cache_dir="${XDG_CACHE_HOME:-$HOME/.cache}/rpimultiemu/$cache_sub"
    mkdir -p "$cache_dir"
    local release_json zip_url zip_name zip_path
    local auth_token="${GITHUB_TOKEN:-${GH_TOKEN:-}}"
    local curl_args=(-fsSL --retry 3 -H "Accept: application/vnd.github+json")
    if [ -n "$auth_token" ]
    then
        curl_args+=(-H "Authorization: Bearer $auth_token")
    fi
    release_json=$(curl "${curl_args[@]}" "https://api.github.com/repos/$repo/releases/latest")
    zip_url=$(printf '%s' "$release_json" | python3 -c "
import sys, json, fnmatch
r = json.load(sys.stdin)
pat = sys.argv[1]
for a in r['assets']:
    if fnmatch.fnmatch(a['name'], pat):
        print(a['browser_download_url'])
        sys.exit(0)
sys.exit(1)
" "$pattern")
    zip_name=$(basename "$zip_url")
    zip_path="$cache_dir/$zip_name"
    if [ ! -s "$zip_path" ]
    then
        echo "Downloading $zip_name from $repo..." >&2
        curl -fsSL --retry 3 -o "$zip_path" "$zip_url"
    else
        echo "Using cached $zip_name" >&2
    fi
    printf '%s\n' "$zip_path"
}

TMP_WORK=$(mktemp -d)
trap 'rm -rf "$TMP_WORK"' EXIT
TMP_BM800PAD="$TMP_WORK/bm800pad"
TMP_C64="$TMP_WORK/bmc64"
mkdir -p "$TMP_BM800PAD" "$TMP_C64"

if [ -n "$BM800PAD_ZIP" ]
then
    echo "Extracting $(basename "$BM800PAD_ZIP")..."
    python3 -c "import zipfile,sys; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])" "$BM800PAD_ZIP" "$TMP_BM800PAD"
    BM800PAD_ROOT="$TMP_BM800PAD"
elif [ -n "$BM800PAD_DIR" ]
then
    BM800PAD_ROOT="$BM800PAD_DIR"
elif [ -s "$BUILD_DIR/bm800pad/kernel8-rpi4.img" ]
then
    BM800PAD_ROOT="$BUILD_DIR/bm800pad"
else
    "$SRC_DIR/build_bm800pad.sh" --out "$BUILD_DIR/bm800pad"
    BM800PAD_ROOT="$BUILD_DIR/bm800pad"
fi

if [ ! -f "$BM800PAD_ROOT/kernel8-rpi4.img" ]
then
    FOUND=$(find "$BM800PAD_ROOT" -maxdepth 2 -name "kernel8-rpi4.img" -print -quit)
    [ -n "$FOUND" ] && BM800PAD_ROOT=$(dirname "$FOUND")
fi

if [ -n "$BMC64_ZIP" ]
then
    echo "Extracting $(basename "$BMC64_ZIP")..."
    python3 -c "import zipfile,sys; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])" "$BMC64_ZIP" "$TMP_C64"
    C64_ROOT="$TMP_C64"
elif [ -n "$BMC64_DIR" ]
then
    C64_ROOT="$BMC64_DIR"
elif [ -s "$BUILD_DIR/bmc64/kernel8.img" ]
then
    C64_ROOT="$BUILD_DIR/bmc64"
else
    "$SRC_DIR/build_bmc64.sh" --out "$BUILD_DIR/bmc64"
    C64_ROOT="$BUILD_DIR/bmc64"
fi

if [ ! -f "$C64_ROOT/kernel8.img" ]
then
    FOUND=$(find "$C64_ROOT" -maxdepth 2 -name "kernel8.img" -print -quit)
    [ -n "$FOUND" ] && C64_ROOT=$(dirname "$FOUND")
fi

for k in "${IN_REPO_KERNELS[@]}"
do
    if [ ! -s "$KERNELS_DIR/$k" ]
    then
        echo "Missing $k in $KERNELS_DIR" >&2
        exit 1
    fi
done

ARMSTUB_BIN=""
if [ -s "$KERNELS_DIR/armstub8-rpi4.bin" ]
then
    ARMSTUB_BIN="$KERNELS_DIR/armstub8-rpi4.bin"
elif [ -s "$BM800PAD_ROOT/armstub8-rpi4.bin" ]
then
    ARMSTUB_BIN="$BM800PAD_ROOT/armstub8-rpi4.bin"
else
    echo "Missing armstub8-rpi4.bin in $KERNELS_DIR (and $BM800PAD_ROOT)" >&2
    exit 1
fi

if [ ! -s "$BM800PAD_ROOT/kernel8-rpi4.img" ]
then
    echo "BM800Pad package is missing Pi 4 kernel (kernel8-rpi4.img) in $BM800PAD_ROOT" >&2
    exit 1
fi

if [ ! -s "$C64_ROOT/kernel8.img" ]
then
    echo "BMC64 release archive is missing Pi 4 kernel (kernel8.img)." >&2
    exit 1
fi

rm -rf "$OUT_DIR"
mkdir -p "$OUT_DIR" "$OUT_DIR/firmware" "$OUT_DIR/licenses"

# 1. Raspberry Pi 4 shared firmware, DTBs, ARM stub, and Wi-Fi firmware.
cp "$SRC_DIR/sdcard/firmware/bcm2711-rpi-4-b.dtb" \
   "$SRC_DIR/sdcard/firmware/bcm2711-rpi-400.dtb" \
   "$SRC_DIR/sdcard/firmware/fixup4.dat" \
   "$SRC_DIR/sdcard/firmware/start4.elf" \
   "$SRC_DIR/sdcard/firmware/LICENCE.broadcom" \
   "$SRC_DIR/sdcard/firmware/COPYING.linux" \
   "$OUT_DIR/"
cp "$ARMSTUB_BIN" "$OUT_DIR/armstub8-rpi4.bin"
if [ -d "$BM800PAD_ROOT/firmware" ]
then
    cp -r "$BM800PAD_ROOT"/firmware/* "$OUT_DIR/firmware/"
fi
if [ -d "$C64_ROOT/firmware" ]
then
    cp -rn "$C64_ROOT"/firmware/* "$OUT_DIR/firmware/" 2>/dev/null || cp -r "$C64_ROOT"/firmware/* "$OUT_DIR/firmware/"
fi
[ -f "$BM800PAD_ROOT/wpa_supplicant.conf.example" ] && cp "$BM800PAD_ROOT/wpa_supplicant.conf.example" "$OUT_DIR/"

# 2. System 1: Atari 7800 (BM7800) -> /atari7800/{bios,roms,states}
cp "$KERNELS_DIR/bm7800-rpi4.img" "$OUT_DIR/bm7800-rpi4.img"
mkdir -p "$OUT_DIR/atari7800/bios" "$OUT_DIR/atari7800/roms" "$OUT_DIR/atari7800/states"
cp "$SRC_DIR/docs/ROM_README.txt" "$OUT_DIR/atari7800/bios/README.txt"
printf '%s\r\n' "Place Atari 7800 cartridge images here: .a78 .bin .cdf" > "$OUT_DIR/atari7800/roms/README.txt"
printf '%s\r\n' "Saved states (.s0 - .s9) are stored here automatically." > "$OUT_DIR/atari7800/states/README.txt"

# 3. System 2: Atari 800XL / XE / 5200 (BM800Pad) -> /atari800/{ROM,disks,programs,carts,tapes,states}
#    (BM800Pad uses root=/atari800 in cmdline-bm800pad.txt)
cp "$BM800PAD_ROOT/kernel8-rpi4.img" "$OUT_DIR/bm800pad-rpi4.img"
mkdir -p "$OUT_DIR/atari800"
for item in ROM disks programs carts tapes states
do
    if [ -e "$BM800PAD_ROOT/$item" ]
    then
        cp -r "$BM800PAD_ROOT/$item" "$OUT_DIR/atari800/"
    else
        mkdir -p "$OUT_DIR/atari800/$item"
    fi
done

# 4. System 3: Commodore 64 (BMC64) -> unified /C64/{bios,disks,carts,tapes,prg,snapshots}
#    (settings.txt sets dir_convention=1 so BMC64 natively browses /C64/<dir>;
#     the Boot Menu automatically syncs BIOS/drive ROMs from /C64/bios/ into /C64/.)
cp "$C64_ROOT/kernel8.img" "$OUT_DIR/bmc64-rpi4.img"
[ -f "$C64_ROOT/machines.txt" ] && cp "$C64_ROOT/machines.txt" "$OUT_DIR/"
cp "$SRC_DIR/sdcard/settings.txt" "$OUT_DIR/settings.txt"
mkdir -p "$OUT_DIR/C64" "$OUT_DIR/tmp"
if [ -d "$C64_ROOT/C64" ]
then
    cp -r "$C64_ROOT/C64/." "$OUT_DIR/C64/"
fi
rm -f "$OUT_DIR/C64/PUT_ROMS_HERE"
mkdir -p "$OUT_DIR/C64/bios" "$OUT_DIR/C64/disks" "$OUT_DIR/C64/carts" \
         "$OUT_DIR/C64/tapes" "$OUT_DIR/C64/prg" "$OUT_DIR/C64/snapshots"
for item in disks carts tapes snapshots
do
    if [ -d "$C64_ROOT/$item/C64" ]
    then
        cp -r "$C64_ROOT/$item/C64/." "$OUT_DIR/C64/$item/"
    fi
done
if [ -d "$C64_ROOT/prg" ]
then
    cp -r "$C64_ROOT/prg/." "$OUT_DIR/C64/prg/"
fi
cp "$SRC_DIR/docs/C64_ROMS_README.txt" "$OUT_DIR/C64/bios/README.txt"
cp "$SRC_DIR/docs/C64_ROMS_README.txt" "$OUT_DIR/C64/README.txt"
printf '%s\r\n' "Place Commodore 64 disk images (.d64 .g64 .d71 .d81) and .prg files here." > "$OUT_DIR/C64/disks/README.txt"
printf '%s\r\n' "Place Commodore 64 cartridge images here: .crt .bin" > "$OUT_DIR/C64/carts/README.txt"
printf '%s\r\n' "Place Commodore 64 tape images here: .tap .t64" > "$OUT_DIR/C64/tapes/README.txt"
printf '%s\r\n' "Place Commodore 64 program files here: .prg .p00" > "$OUT_DIR/C64/prg/README.txt"
printf '%s\r\n' "BMC64 snapshots are stored here." > "$OUT_DIR/C64/snapshots/README.txt"

# 5. System 4: ColecoVision (BMColeco / Gearcoleco) -> /coleco/{bios,roms,states}
cp "$KERNELS_DIR/bmcoleco-rpi4.img" "$OUT_DIR/bmcoleco-rpi4.img"
mkdir -p "$OUT_DIR/coleco/bios" "$OUT_DIR/coleco/roms" "$OUT_DIR/coleco/states"
cp "$SRC_DIR/docs/COLECO_BIOS_README.txt" "$OUT_DIR/coleco/bios/README.txt"
printf '%s\r\n' "Place ColecoVision cartridge images here: .col .cv .rom .bin .zip" > "$OUT_DIR/coleco/roms/README.txt"
printf '%s\r\n' "BMColeco saved states (.s0 - .s9) are stored here automatically." > "$OUT_DIR/coleco/states/README.txt"

# 6. System 5: Atari 2600 VCS (BM2600Pad / Stella + GPIO/4-Paddles) -> /atari2600/{roms,states}
cp "$KERNELS_DIR/bm2600pad-rpi4.img" "$OUT_DIR/bm2600pad-rpi4.img"
mkdir -p "$OUT_DIR/atari2600/roms" "$OUT_DIR/atari2600/states"
printf '%s\r\n' "Place Atari 2600 cartridge images here: .a26 .bin .rom .zip (no BIOS required)." > "$OUT_DIR/atari2600/roms/README.txt"
printf '%s\r\n' "BM2600Pad saved states (.s0 - .s9) are stored here automatically." > "$OUT_DIR/atari2600/states/README.txt"

# 7. System 6: FinalBurn Neo Full + GPIO/4-Paddles (FBNeoFullPad) -> /fbneofullpad/{bios,roms,states,saves,configs}
cp "$KERNELS_DIR/fbneofullpad-rpi4.img" "$OUT_DIR/fbneofullpad-rpi4.img"
mkdir -p "$OUT_DIR/fbneofullpad/bios/fbneo" "$OUT_DIR/fbneofullpad/roms" \
         "$OUT_DIR/fbneofullpad/states" "$OUT_DIR/fbneofullpad/saves/fbneo" \
         "$OUT_DIR/fbneofullpad/configs"
cp "$SRC_DIR/docs/FBNEOFULLPAD_BIOS_README.txt" "$OUT_DIR/fbneofullpad/bios/README.txt"
cp "$SRC_DIR/sdcard/fbneofullpad-configs/warlords.cfg" "$OUT_DIR/fbneofullpad/configs/warlords.cfg"
cp "$SRC_DIR/sdcard/fbneofullpad-configs/README.txt"   "$OUT_DIR/fbneofullpad/configs/README.txt"
printf '%s\r\n' "Place FinalBurn Neo full romset files here: .zip .7z .chd .cue .ccd .m3u (see /fbneofullpad/bios/README.txt for console subfolders & BIOS)." > "$OUT_DIR/fbneofullpad/roms/README.txt"
printf '%s\r\n' "FBNeoFullPad saved states (.s0 - .s9) are stored here automatically." > "$OUT_DIR/fbneofullpad/states/README.txt"
printf '%s\r\n' "FBNeoFullPad NVRAM, EEPROM, SRAM, and high-score saves are stored here automatically." > "$OUT_DIR/fbneofullpad/saves/README.txt"

# 8. Merge licenses from all 6 projects (preserve upstream license READMEs).
if [ -d "$BM800PAD_ROOT/licenses" ]
then
    cp -r "$BM800PAD_ROOT"/licenses/* "$OUT_DIR/licenses/"
    [ -f "$BM800PAD_ROOT/licenses/README.txt" ] && cp "$BM800PAD_ROOT/licenses/README.txt" "$OUT_DIR/licenses/README-BM800Pad.txt"
fi
if [ -d "$C64_ROOT/licenses" ]
then
    cp -r "$C64_ROOT"/licenses/* "$OUT_DIR/licenses/"
    [ -f "$C64_ROOT/licenses/README.txt" ] && cp "$C64_ROOT/licenses/README.txt" "$OUT_DIR/licenses/README-BMC64.txt"
fi
cp -r "$SRC_DIR"/sdcard/licenses/* "$OUT_DIR/licenses/"
cp "$SRC_DIR/LICENSE" "$OUT_DIR/LICENSE.txt"

# 9. Install 6-system Boot Menu kernel and RPIMultiEmu configs (Pi 4).
cp "$KERNELS_DIR/bootmenu-rpi4.img" "$OUT_DIR/bootmenu-rpi4.img"
cp "$SRC_DIR/sdcard/config.txt"                "$OUT_DIR/config.txt"
cp "$SRC_DIR/sdcard/cmdline.txt"               "$OUT_DIR/cmdline.txt"
cp "$SRC_DIR/sdcard/cmdline-bm7800.txt"        "$OUT_DIR/cmdline-bm7800.txt"
cp "$SRC_DIR/sdcard/cmdline-bm800pad.txt"      "$OUT_DIR/cmdline-bm800pad.txt"
cp "$SRC_DIR/sdcard/cmdline-bmc64.txt"         "$OUT_DIR/cmdline-bmc64.txt"
cp "$SRC_DIR/sdcard/cmdline-bmcoleco.txt"      "$OUT_DIR/cmdline-bmcoleco.txt"
cp "$SRC_DIR/sdcard/cmdline-bm2600pad.txt"     "$OUT_DIR/cmdline-bm2600pad.txt"
cp "$SRC_DIR/sdcard/cmdline-fbneofullpad.txt"  "$OUT_DIR/cmdline-fbneofullpad.txt"
cp "$SRC_DIR/docs/SDCARD_README.txt"           "$OUT_DIR/README.txt"

# 10. Verify every required RPIMultiEmu Pi 4 SD card file and kernel version string.
if ! "$SRC_DIR/check_release_files.sh" "$OUT_DIR"
then
    echo "BUILD FAILED: RPIMultiEmu SD card files in $OUT_DIR are not complete." >&2
    exit 1
fi

echo "Staged RPIMultiEmu 6-system bare-metal SD card (Pi 4) in $OUT_DIR ($(sh tools/version.sh))"
