#!/bin/bash
#
# check_release_files.sh - verifies staged RPIMultiEmu 6-system Pi 4 SD card files.
#
#   ./check_release_files.sh [RELEASE_DIRECTORY]
#

set -euo pipefail

SRC_DIR=$(cd "$(dirname "$0")" && pwd)

RELEASE_DIRECTORY=${1:-$SRC_DIR/build/sdcard}
RELEASE_DIRECTORY=${RELEASE_DIRECTORY%/}

if [ ! -d "$RELEASE_DIRECTORY" ]
then
    echo "Release directory does not exist: $RELEASE_DIRECTORY" >&2
    exit 2
fi

REQUIRED=(
    "bootmenu-rpi4.img"
    "bm7800-rpi4.img"
    "bm800pad-rpi4.img"
    "bmc64-rpi4.img"
    "bmcoleco-rpi4.img"
    "bm2600pad-rpi4.img"
    "fbneofullpad-rpi4.img"
    "armstub8-rpi4.bin"
    "start4.elf"
    "fixup4.dat"
    "bcm2711-rpi-4-b.dtb"
    "bcm2711-rpi-400.dtb"
    "LICENCE.broadcom"
    "COPYING.linux"
    "config.txt"
    "cmdline.txt"
    "cmdline-bm7800.txt"
    "cmdline-bm800pad.txt"
    "cmdline-bmc64.txt"
    "cmdline-bmcoleco.txt"
    "cmdline-bm2600pad.txt"
    "cmdline-fbneofullpad.txt"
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
    "fbneofullpad/roms/README.txt"
    "fbneofullpad/bios/README.txt"
    "fbneofullpad/states/README.txt"
    "fbneofullpad/saves/README.txt"
    "fbneofullpad/configs/warlords.cfg"
    "fbneofullpad/configs/README.txt"
    "LICENSE.txt"
    "licenses/README.txt"
    "licenses/Apache-2.0.txt"
    "licenses/BMC64-VICE.txt"
    "licenses/GPL-2.0.txt"
    "licenses/ProSystem.txt"
    "licenses/BupBoop.txt"
    "licenses/crt-pi.txt"
    "licenses/FatFs.txt"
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
    if [ ! -e "$RELEASE_DIRECTORY/$f" ]
    then
        echo "Missing: $f" >&2
        problems=1
    elif [ ! -d "$RELEASE_DIRECTORY/$f" ] && [ ! -s "$RELEASE_DIRECTORY/$f" ]
    then
        echo "Empty: $f" >&2
        problems=1
    fi
done

semver=$(sh "$SRC_DIR/tools/version.sh" --semver)
gitrev=$(sh "$SRC_DIR/tools/version.sh" --git)

check_kernel_version() {
    local img="$1"
    local expected="$2"
    local path="$RELEASE_DIRECTORY/$img"
    if [ -s "$path" ] && ! grep -qaF "$expected" "$path"
    then
        echo "$img does not contain \"$expected\": rebuild it" >&2
        problems=1
    fi
}

check_kernel_version "bootmenu-rpi4.img"     "RPIMultiEmu Boot Menu ${semver} (${gitrev})"
check_kernel_version "bm7800-rpi4.img"       "BM7800 ${semver} (${gitrev},"
check_kernel_version "bmcoleco-rpi4.img"     "BMColeco ${semver} (${gitrev},"
check_kernel_version "bm2600pad-rpi4.img"    "BM2600Pad ${semver} (${gitrev},"
check_kernel_version "fbneofullpad-rpi4.img" "FBNeoFullPad ${semver} (${gitrev},"

if [ "$problems" -ne 0 ]
then
    echo "RPIMultiEmu release files in $RELEASE_DIRECTORY are not complete." >&2
    exit 1
fi

echo "RPIMultiEmu release files in $RELEASE_DIRECTORY are complete."
