# Building RPIMultiEmu

RPIMultiEmu compiles on Linux (Ubuntu 22.04/24.04, Debian, or Windows WSL2 Ubuntu) using the 64-bit Arm GNU Toolchain (`aarch64-none-elf`), or automatically via GitHub Actions.

## Prerequisites (Linux / WSL2)

```bash
sudo apt-get update
sudo apt-get install -y build-essential texinfo git curl wget xz-utils
# Additional tools needed if building BM800Pad from source for the Pi 5 multi-boot SD card:
sudo apt-get install -y imagemagick python3-pil
```

`get_gnu_toolchain.sh` automatically downloads and caches the pinned `aarch64-none-elf` Arm GNU Toolchain (`15.2.rel1`) into `~/.cache/rpimultiemu/toolchains/`. To use an already-installed `aarch64-none-elf-gcc` on `PATH`, set `RPIMULTIEMU_ALLOW_ANY_TOOLCHAIN=1`.

## Building a Bootable SD Card

```bash
# Run PC unit tests, build Pi 4 & Pi 5 kernels, and stage build/sdcard/
./build_sdcard.sh

# Build only Raspberry Pi 4 (kernel8-rpi4.img + armstub8-rpi4.bin)
./build_sdcard.sh pi4

# Build only Raspberry Pi 5 (kernel_2712.img)
./build_sdcard.sh pi5
```

Copy everything inside `build/sdcard/` to the root of a FAT32-formatted SD card.

## Fast Iteration During Development

After running `./make_all.sh pi4` (or `pi5`) once, `circle-stdlib` and Circle's FatFS addon are already built for that board. Rebuild just the BM7800 kernel quickly with:

```bash
source ./get_gnu_toolchain.sh
make -j$(nproc)
```

Or re-stage without cleaning `circle-stdlib`:

```bash
./build_sdcard.sh pi4 --skip-patches
```

When switching between `pi4` and `pi5`, run `./clean_all.sh` first (`build_sdcard.sh` handles this automatically when building both boards).

## Running the PC Unit Tests

```bash
tools/hostsim/run_tests.sh
tools/pi4kms/run_tests.sh
tools/pi4scaler/run_tests.sh
```

## Building the Pi 5 7-System Multi-Boot SD Card

```bash
# Builds Pi 5 kernels (BM7800, Boot Menu, BMColeco, BM2600Pad, BMFBNeo, BMFBNeoFull),
# builds BM800Pad from hall9003-arch/BM800Pad (experiment branch), fetches BMC64,
# and stages build/sdcard-multiboot/
./build_multiboot_sdcard.sh

# Or build BM800Pad independently into build/bm800pad/:
./build_bm800pad.sh

# Or pass a pre-built BM800Pad directory or zip:
./build_multiboot_sdcard.sh --bm800pad-dir /path/to/bm800pad-sdcard
./build_multiboot_sdcard.sh --bm800pad-zip /path/to/bm800pad.zip
```

## Building via GitHub Actions (No Local Linux Required)

Push this repository to GitHub. The workflow in `.github/workflows/build.yml` runs all PC tests, builds standalone BM7800 for `pi4` & `pi5`, builds `BM800Pad` (`experiment` branch) for `pi5`, verifies the standalone SD card layout, and publishes two downloadable artifacts:
- **`bm7800-sdcard-pi4-pi5`** — Standalone BM7800 for Raspberry Pi 4 and Pi 5
- **`rpimultiemu-pi5`** — RPIMultiEmu 7-system Bare-Metal Multi-Boot SD card for Raspberry Pi 5 (BM7800 + BM800Pad + BMC64 + BMColeco + BM2600Pad + BMFBNeo + BMFBNeoFull)
