# Changelog

## Unreleased
- Added **BMFBNeoFull** (`bmfbneofull-rpi5.img`, `cmdline-bmfbneofull.txt`, `SD:/bmfbneofull.cfg`, `/fbneofull/{bios,roms,states,saves}`) as a separate 7th Boot Menu system alongside arcade-only `BMFBNeo`, compiling upstream `libretro/FBNeo`'s full `Makefile.all` driver set (all Arcade boards plus Mega Drive/32X/Sega CD, NES/FDS, SNES, GBA, PC Engine/TG16/SuperGrafx/CD, SMS/GG/SG-1000, ColecoVision, MSX1, ZX Spectrum, Channel F, Astrocade, Atari 2600, Neo Geo Pocket, and Neo Geo CD) with `.zip`/`.7z`/`.chd`/`.cue`/`.ccd`/`.m3u` browser support, dynamically growing directory listing up to 32,768 entries, isolated generated `driverlist.h`, and increased Circle `KERNEL_MAX_SIZE` to 256 MB.
- Replaced `BM2600` with **BM2600Pad** (`bm2600pad-rpi5.img`, `cmdline-bm2600pad.txt`, `SD:/bm2600pad.cfg`), adding native Raspberry Pi 5 RP2040-Zero UART3 (`GPIO 8/9`, 921,600 baud) 4-paddle support, per-port GPIO joystick/paddle auto-detection (`joy1_mode=auto`, `joy2_mode=auto`), direct Stella `Paddles::setDirectResistance()` integration, configurable paddle sweep ranges, a Live Controller & Paddle Test OSD screen, and PC `bm2600pad_test` unit tests.
- Renamed the multi-system project from BM7800 to **RPIMultiEmu** (keeping `BM7800` as the name of the Atari 7800 emulator core alongside `BM800Pad`, `BMC64`, `BMColeco`, `BM2600Pad`, and `BMFBNeo`).

## 0.1.0
- Initial release of BM7800 for Raspberry Pi 4 (B/400) and Raspberry Pi 5 (5/500/500+).
- Lean offline 64-bit bare-metal Circle kernel adapted from `aminch/bma800xl` with KMS exact refresh-rate locking (59.92 Hz NTSC / 49.86 Hz PAL), V3D 4.2 & 7.1 GPU CRT shaders, ARM NEON fallback, HDMI/headphone audio, and Pi 5 fan control.
- Integrated ProSystem + BupBoop Atari 7800 core with A78 v3/v4 header parsing, SuperGame 256K/512K bankswitching, Bankset split CPU/MARIA ROM support, XM 128KB banked RAM, POKEY (`$4000`/`$0450`/`$0440`/`$0800`) + `RANDOM`, and BIOS save-state bounds fix.
- Added embedded 8x8 bitmap OSD menu, SD + USB stick cartridge browser, 10 save-state slots, DC-blocked VSync-locked audio resampler, and 2-button ProLine GPIO joystick support.
- Added GitHub Actions CI workflow and PC host/KMS/scaler unit tests.
