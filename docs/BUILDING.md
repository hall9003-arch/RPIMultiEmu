# Building RPIMultiEmu

RPIMultiEmu compiles on Linux (Ubuntu 22.04/24.04, Debian, or Windows WSL2 Ubuntu) using the 64-bit Arm GNU Toolchain (`aarch64-none-elf`), or automatically via GitHub Actions.

## Prerequisites (Linux / WSL2)

```bash
sudo apt-get update
sudo apt-get install -y build-essential texinfo git curl wget xz-utils imagemagick python3-pil
```

`get_gnu_toolchain.sh` automatically downloads and caches the pinned `aarch64-none-elf` Arm GNU Toolchain (`15.2.rel1`) into `~/.cache/rpimultiemu/toolchains/`. To use an already-installed `aarch64-none-elf-gcc` on `PATH`, set `RPIMULTIEMU_ALLOW_ANY_TOOLCHAIN=1`.

## Building the Raspberry Pi 4 6-System SD Card

```bash
# Run PC unit tests, build all 5 in-repo Pi 4 kernels (BM7800, Boot Menu,
# BMColeco, BM2600Pad, FBNeoFullPad) + armstub8-rpi4.bin with GeeekPi DeskPi Lite
# dual-xHCI front USB support, build BM800Pad (bm800rpi4) from hall9003-arch/BM800Pad
# (main branch) and BMC64 C64 (patched with dual-xHCI) from randyrossi/bmc64,
# verify, and stage build/sdcard/
./build_sdcard.sh

# Or build BM800Pad / BMC64 independently into build/bm800pad/ and build/bmc64/:
./build_bm800pad.sh
./build_bmc64.sh

# Or pass pre-built BM800Pad / BMC64 directories or zips:
./build_sdcard.sh --bm800pad-dir /path/to/bm800pad-sdcard --bmc64-dir /path/to/bmc64
```

Copy everything inside `build/sdcard/` to the root of a FAT32-formatted SD card.

## Fast Iteration During Development

After running `./make_all.sh` once, `circle-stdlib`, Circle's FatFS addon, and `armstub8-rpi4.bin` are already built for Raspberry Pi 4. Rebuild individual kernels quickly with:

```bash
source ./get_gnu_toolchain.sh
make -j$(nproc)                          # bm7800-rpi4.img
make -f Makefile.bootmenu -j$(nproc)     # bootmenu-rpi4.img
make -f Makefile.coleco -j$(nproc)       # bmcoleco-rpi4.img
make -f Makefile.a2600 -j$(nproc)        # bm2600pad-rpi4.img
make -f Makefile.fbneofullpad -j$(nproc) # fbneofullpad-rpi4.img
```

Or rebuild all 5 in-repo kernels and re-stage without cleaning `circle-stdlib`:

```bash
./build_sdcard.sh --skip-patches
./build_sdcard.sh --kernels-only --skip-patches --skip-tests
```

## Running the PC Unit Tests

```bash
tools/hostsim/run_tests.sh
tools/pi4kms/run_tests.sh
tools/pi4scaler/run_tests.sh
```

## Building via GitHub Actions (No Local Linux Required)

Push this repository to GitHub. The workflow in `.github/workflows/build.yml` runs all PC tests, compiles all 5 in-repo Raspberry Pi 4 kernels + `armstub8-rpi4.bin`, builds `BM800Pad` (`main` branch, `bm800rpi4`) and `BMC64` (`v5.7.0`, patched with dual-xHCI) for Pi 4, assembles and verifies the 6-system SD card layout, and publishes the downloadable artifact:
- **`rpimultiemu-pi4`** — RPIMultiEmu 6-system Bare-Metal Multi-Boot SD card for Raspberry Pi 4 (`BM7800` + `BM800Pad` + `BMC64` + `BMColeco` + `BM2600Pad` + `FBNeoFullPad`) with GeeekPi DeskPi Lite front USB support
