#!/bin/bash
#
# build_multiboot_sdcard.sh - stages a combined 7-system RPIMultiEmu
# bare-metal multi-boot FAT32 SD card image for Raspberry Pi 5 in
# build/sdcard-multiboot/:
#   1. Atari 7800 ProSystem   (BM7800)     -> /atari7800/{bios,roms,states}
#   2. Atari 800XL / XE/5200  (BM800Pad)   -> /atari800/{ROM,disks,programs,carts,tapes,states}
#   3. Commodore 64           (BMC64)      -> /C64/{bios,disks,carts,tapes,prg,snapshots}
#   4. ColecoVision           (BMColeco)   -> /coleco/{bios,roms,states}
#   5. Atari 2600 VCS         (BM2600Pad)  -> /atari2600/{roms,states}
#   6. FinalBurn Neo Arcade   (BMFBNeo)     -> /fbneo/{bios,roms,states,saves}
#   7. FinalBurn Neo Full     (BMFBNeoFull) -> /fbneofull/{bios,roms,states,saves}
#
# Usage:
#   ./build_multiboot_sdcard.sh [--from-staged DIR] [--bootmenu-dir DIR] \
#                               [--bm800pad-dir DIR] [--bm800pad-zip FILE] \
#                               [--coleco-dir DIR] [--a2600-dir DIR] \
#                               [--fbneo-dir DIR] [--fbneofull-dir DIR] \
#                               [--bmc64-zip FILE] [--out DIR]
#

set -euo pipefail

SRC_DIR=$(cd "$(dirname "$0")" && pwd)
STAGED_BM7800=""
BOOTMENU_DIR="$SRC_DIR/build/bootmenu"
BM800PAD_DIR=""
BM800PAD_ZIP=""
COLECO_DIR="$SRC_DIR/build/coleco-kernels"
A2600_DIR="$SRC_DIR/build/a2600-kernels"
FBNEO_DIR="$SRC_DIR/build/fbneo-kernels"
FBNEOFULL_DIR="$SRC_DIR/build/fbneofull-kernels"
BMC64_ZIP=""
OUT_DIR="$SRC_DIR/build/sdcard-multiboot"

while [ "$#" -gt 0 ]
do
    case "$1" in
        --from-staged)  STAGED_BM7800="$2"; shift 2 ;;
        --bootmenu-dir) BOOTMENU_DIR="$2"; shift 2 ;;
        --bm800pad-dir) BM800PAD_DIR="$2"; shift 2 ;;
        --bm800pad-zip) BM800PAD_ZIP="$2"; shift 2 ;;
        --coleco-dir)   COLECO_DIR="$2"; shift 2 ;;
        --a2600-dir)    A2600_DIR="$2"; shift 2 ;;
        --fbneo-dir)     FBNEO_DIR="$2"; shift 2 ;;
        --fbneofull-dir) FBNEOFULL_DIR="$2"; shift 2 ;;
        --bmc64-zip)     BMC64_ZIP="$2"; shift 2 ;;
        --out)           OUT_DIR="$2"; shift 2 ;;
        *) echo "Usage: $0 [--from-staged DIR] [--bootmenu-dir DIR] [--bm800pad-dir DIR] [--bm800pad-zip FILE] [--coleco-dir DIR] [--a2600-dir DIR] [--fbneo-dir DIR] [--fbneofull-dir DIR] [--bmc64-zip FILE] [--out DIR]" >&2; exit 1 ;;
    esac
done

cd "$SRC_DIR"

if [ -z "$STAGED_BM7800" ]
then
    ./build_sdcard.sh pi5
    STAGED_BM7800="$SRC_DIR/build/sdcard"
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

if [ -z "$BMC64_ZIP" ]
then
    BMC64_ZIP=$(fetch_latest_zip "randyrossi/bmc64" "bmc64" "bmc64-*.files.zip")
fi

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
elif [ -s "$SRC_DIR/build/bm800pad/kernel_2712.img" ]
then
    BM800PAD_ROOT="$SRC_DIR/build/bm800pad"
else
    "$SRC_DIR/build_bm800pad.sh" --out "$SRC_DIR/build/bm800pad"
    BM800PAD_ROOT="$SRC_DIR/build/bm800pad"
fi

if [ ! -f "$BM800PAD_ROOT/kernel_2712.img" ]
then
    FOUND=$(find "$BM800PAD_ROOT" -maxdepth 2 -name "kernel_2712.img" -print -quit)
    [ -n "$FOUND" ] && BM800PAD_ROOT=$(dirname "$FOUND")
fi

echo "Extracting $(basename "$BMC64_ZIP")..."
python3 -c "import zipfile,sys; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])" "$BMC64_ZIP" "$TMP_C64"

# Locate archive root (handle either flat zip or single top-level folder).
C64_ROOT="$TMP_C64"
if [ ! -f "$C64_ROOT/kernel_2712.img" ]
then
    FOUND=$(find "$TMP_C64" -maxdepth 2 -name "kernel_2712.img" -print -quit)
    [ -n "$FOUND" ] && C64_ROOT=$(dirname "$FOUND")
fi

if [ ! -s "$STAGED_BM7800/kernel_2712.img" ]
then
    echo "Missing Pi 5 BM7800 kernel (kernel_2712.img) in $STAGED_BM7800" >&2
    exit 1
fi

if [ ! -s "$BM800PAD_ROOT/kernel_2712.img" ]
then
    echo "BM800Pad package is missing Pi 5 kernel (kernel_2712.img) in $BM800PAD_ROOT" >&2
    exit 1
fi

if [ ! -s "$C64_ROOT/kernel_2712.img" ]
then
    echo "BMC64 release archive is missing Pi 5 kernel (kernel_2712.img)." >&2
    exit 1
fi

if [ ! -s "$BOOTMENU_DIR/bootmenu-rpi5.img" ]
then
    echo "Missing bootmenu-rpi5.img in $BOOTMENU_DIR" >&2
    exit 1
fi

if [ ! -s "$COLECO_DIR/bmcoleco-rpi5.img" ]
then
    echo "Missing bmcoleco-rpi5.img in $COLECO_DIR" >&2
    exit 1
fi

if [ ! -s "$A2600_DIR/bm2600pad-rpi5.img" ]
then
    echo "Missing bm2600pad-rpi5.img in $A2600_DIR" >&2
    exit 1
fi

if [ ! -s "$FBNEO_DIR/bmfbneo-rpi5.img" ]
then
    echo "Missing bmfbneo-rpi5.img in $FBNEO_DIR" >&2
    exit 1
fi

if [ ! -s "$FBNEOFULL_DIR/bmfbneofull-rpi5.img" ]
then
    echo "Missing bmfbneofull-rpi5.img in $FBNEOFULL_DIR" >&2
    exit 1
fi

rm -rf "$OUT_DIR"
mkdir -p "$OUT_DIR" "$OUT_DIR/firmware" "$OUT_DIR/licenses"

# 1. Raspberry Pi 5 shared DTBs, overlays, and Wi-Fi firmware.
cp "$SRC_DIR/sdcard/firmware/bcm2712-rpi-5-b.dtb" \
   "$SRC_DIR/sdcard/firmware/bcm2712d0-rpi-5-b.dtb" \
   "$SRC_DIR/sdcard/firmware/bcm2712-rpi-500.dtb" \
   "$SRC_DIR/sdcard/firmware/COPYING.linux" \
   "$OUT_DIR/"
cp -r "$SRC_DIR/sdcard/firmware/overlays" "$OUT_DIR/"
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
cp "$STAGED_BM7800/kernel_2712.img" "$OUT_DIR/bm7800-rpi5.img"
mkdir -p "$OUT_DIR/atari7800/bios" "$OUT_DIR/atari7800/roms" "$OUT_DIR/atari7800/states"
cp "$STAGED_BM7800/atari7800/bios/README.txt"   "$OUT_DIR/atari7800/bios/README.txt"
cp "$STAGED_BM7800/atari7800/roms/README.txt"   "$OUT_DIR/atari7800/roms/README.txt"
cp "$STAGED_BM7800/atari7800/states/README.txt" "$OUT_DIR/atari7800/states/README.txt"

# 3. System 2: Atari 800XL / XE / 5200 (BM800Pad) -> /atari800/{ROM,disks,programs,carts,tapes,states}
#    (BM800Pad uses root=/atari800 in cmdline-bm800pad.txt)
cp "$BM800PAD_ROOT/kernel_2712.img" "$OUT_DIR/bm800pad-rpi5.img"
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
cp "$C64_ROOT/kernel_2712.img" "$OUT_DIR/bmc64-rpi5.img"
[ -f "$C64_ROOT/machines.txt" ] && cp "$C64_ROOT/machines.txt" "$OUT_DIR/"
cp "$SRC_DIR/sdcard/multiboot/settings.txt" "$OUT_DIR/settings.txt"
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
cp "$COLECO_DIR/bmcoleco-rpi5.img" "$OUT_DIR/bmcoleco-rpi5.img"
mkdir -p "$OUT_DIR/coleco/bios" "$OUT_DIR/coleco/roms" "$OUT_DIR/coleco/states"
cp "$SRC_DIR/docs/COLECO_BIOS_README.txt" "$OUT_DIR/coleco/bios/README.txt"
printf '%s\r\n' "Place ColecoVision cartridge images here: .col .cv .rom .bin .zip" > "$OUT_DIR/coleco/roms/README.txt"
printf '%s\r\n' "BMColeco saved states (.s0 - .s9) are stored here automatically." > "$OUT_DIR/coleco/states/README.txt"

# 6. System 5: Atari 2600 VCS (BM2600Pad / Stella + GPIO/4-Paddles) -> /atari2600/{roms,states}
cp "$A2600_DIR/bm2600pad-rpi5.img" "$OUT_DIR/bm2600pad-rpi5.img"
mkdir -p "$OUT_DIR/atari2600/roms" "$OUT_DIR/atari2600/states"
printf '%s\r\n' "Place Atari 2600 cartridge images here: .a26 .bin .rom .zip (no BIOS required)." > "$OUT_DIR/atari2600/roms/README.txt"
printf '%s\r\n' "BM2600Pad saved states (.s0 - .s9) are stored here automatically." > "$OUT_DIR/atari2600/states/README.txt"

# 7. System 6: FinalBurn Neo Arcade (BMFBNeo) -> /fbneo/{bios,roms,states,saves}
cp "$FBNEO_DIR/bmfbneo-rpi5.img" "$OUT_DIR/bmfbneo-rpi5.img"
mkdir -p "$OUT_DIR/fbneo/bios" "$OUT_DIR/fbneo/roms" "$OUT_DIR/fbneo/states" "$OUT_DIR/fbneo/saves/fbneo"
cp "$SRC_DIR/docs/FBNEO_BIOS_README.txt" "$OUT_DIR/fbneo/bios/README.txt"
printf '%s\r\n' "Place FinalBurn Neo arcade ROM sets here: .zip .7z (BIOS zips go in /fbneo/bios/)." > "$OUT_DIR/fbneo/roms/README.txt"
printf '%s\r\n' "BMFBNeo saved states (.s0 - .s9) are stored here automatically." > "$OUT_DIR/fbneo/states/README.txt"
printf '%s\r\n' "BMFBNeo arcade NVRAM, EEPROM, and high-score saves are stored here automatically." > "$OUT_DIR/fbneo/saves/README.txt"

# 8. System 7: FinalBurn Neo Full Romset (BMFBNeoFull) -> /fbneofull/{bios,roms,states,saves}
cp "$FBNEOFULL_DIR/bmfbneofull-rpi5.img" "$OUT_DIR/bmfbneofull-rpi5.img"
mkdir -p "$OUT_DIR/fbneofull/bios/fbneo" "$OUT_DIR/fbneofull/roms" \
         "$OUT_DIR/fbneofull/states" "$OUT_DIR/fbneofull/saves/fbneo"
cp "$SRC_DIR/docs/FBNEOFULL_BIOS_README.txt" "$OUT_DIR/fbneofull/bios/README.txt"
printf '%s\r\n' "Place FinalBurn Neo full romset files here: .zip .7z .chd .cue .ccd .m3u (see /fbneofull/bios/README.txt for console subfolders & BIOS)." > "$OUT_DIR/fbneofull/roms/README.txt"
printf '%s\r\n' "BMFBNeoFull saved states (.s0 - .s9) are stored here automatically." > "$OUT_DIR/fbneofull/states/README.txt"
printf '%s\r\n' "BMFBNeoFull NVRAM, EEPROM, SRAM, and high-score saves are stored here automatically." > "$OUT_DIR/fbneofull/saves/README.txt"

# 9. Merge licenses from all 7 projects (preserve upstream license READMEs).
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
cp -r "$STAGED_BM7800"/licenses/* "$OUT_DIR/licenses/"
cp "$SRC_DIR/LICENSE" "$OUT_DIR/LICENSE.txt"

# 10. Install 7-system Boot Menu kernel and multiboot configs (Pi 5).
cp "$BOOTMENU_DIR/bootmenu-rpi5.img" "$OUT_DIR/bootmenu-rpi5.img"
cp "$SRC_DIR/sdcard/multiboot/config.txt"             "$OUT_DIR/config.txt"
cp "$SRC_DIR/sdcard/multiboot/cmdline.txt"            "$OUT_DIR/cmdline.txt"
cp "$SRC_DIR/sdcard/multiboot/cmdline-bm7800.txt"     "$OUT_DIR/cmdline-bm7800.txt"
cp "$SRC_DIR/sdcard/multiboot/cmdline-bm800pad.txt"   "$OUT_DIR/cmdline-bm800pad.txt"
cp "$SRC_DIR/sdcard/multiboot/cmdline-bmc64.txt"      "$OUT_DIR/cmdline-bmc64.txt"
cp "$SRC_DIR/sdcard/multiboot/cmdline-bmcoleco.txt"   "$OUT_DIR/cmdline-bmcoleco.txt"
cp "$SRC_DIR/sdcard/multiboot/cmdline-bm2600pad.txt"  "$OUT_DIR/cmdline-bm2600pad.txt"
cp "$SRC_DIR/sdcard/multiboot/cmdline-bmfbneo.txt"     "$OUT_DIR/cmdline-bmfbneo.txt"
cp "$SRC_DIR/sdcard/multiboot/cmdline-bmfbneofull.txt" "$OUT_DIR/cmdline-bmfbneofull.txt"
cp "$SRC_DIR/docs/MULTIBOOT_README.txt"                "$OUT_DIR/README.txt"

# 11. Verify every required Pi 5 multiboot file is present and non-empty.
REQUIRED=(
    "bootmenu-rpi5.img"
    "bm7800-rpi5.img"
    "bm800pad-rpi5.img"
    "bmc64-rpi5.img"
    "bmcoleco-rpi5.img"
    "bm2600pad-rpi5.img"
    "bmfbneo-rpi5.img"
    "bmfbneofull-rpi5.img"
    "bcm2712-rpi-5-b.dtb"
    "bcm2712d0-rpi-5-b.dtb"
    "bcm2712-rpi-500.dtb"
    "overlays/bcm2712d0.dtbo"
    "COPYING.linux"
    "config.txt"
    "cmdline.txt"
    "cmdline-bm7800.txt"
    "cmdline-bm800pad.txt"
    "cmdline-bmc64.txt"
    "cmdline-bmcoleco.txt"
    "cmdline-bm2600pad.txt"
    "cmdline-bmfbneo.txt"
    "cmdline-bmfbneofull.txt"
    "settings.txt"
    "README.txt"
    "tmp"
    "atari7800/roms/README.txt"
    "atari7800/bios/README.txt"
    "atari7800/states/README.txt"
    "atari800/disks/README.txt"
    "atari800/carts/README.txt"
    "C64/bootstat.txt"
    "C64/README.txt"
    "C64/bios/README.txt"
    "C64/disks/README.txt"
    "C64/carts/README.txt"
    "C64/tapes/README.txt"
    "C64/prg/README.txt"
    "C64/snapshots/README.txt"
    "coleco/roms/README.txt"
    "coleco/bios/README.txt"
    "coleco/states/README.txt"
    "atari2600/roms/README.txt"
    "atari2600/states/README.txt"
    "fbneo/roms/README.txt"
    "fbneo/bios/README.txt"
    "fbneo/states/README.txt"
    "fbneo/saves/README.txt"
    "fbneofull/roms/README.txt"
    "fbneofull/bios/README.txt"
    "fbneofull/states/README.txt"
    "fbneofull/saves/README.txt"
    "LICENSE.txt"
    "licenses/README.txt"
    "licenses/Apache-2.0.txt"
    "licenses/GPL-2.0.txt"
    "licenses/ProSystem.txt"
    "licenses/BupBoop.txt"
    "licenses/crt-pi.txt"
    "licenses/Linux-V3D.txt"
    "licenses/Mesa-MIT.txt"
    "licenses/GCC-Runtime.txt"
    "licenses/newlib.txt"
    "licenses/libgloss.txt"
    "licenses/Gearcoleco.txt"
    "licenses/Blip_Buffer.txt"
    "licenses/miniz.txt"
    "licenses/Stella.txt"
    "licenses/FBNeo.txt"
)

problems=0
for f in "${REQUIRED[@]}"
do
    if [ ! -e "$OUT_DIR/$f" ]
    then
        echo "Missing in multiboot SD card: $f" >&2
        problems=1
    elif [ ! -d "$OUT_DIR/$f" ] && [[ "$f" != *PUT_ROMS_HERE ]] && [ ! -s "$OUT_DIR/$f" ]
    then
        echo "Empty in multiboot SD card: $f" >&2
        problems=1
    fi
done
if [ "$problems" -ne 0 ]
then
    exit 1
fi

echo "Staged RPIMultiEmu 7-system bare-metal multi-boot SD card (Pi 5) in $OUT_DIR"
