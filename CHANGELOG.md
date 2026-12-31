# Changelog

## Unreleased (rpi4 branch)
- Dedicated **Raspberry Pi 4 (`rpi4`)** branch of the 6-system **RPIMultiEmu** suite (`bootmenu-rpi4.img`, `bm7800-rpi4.img`, `bm800pad-rpi4.img`, `bmc64-rpi4.img`, `bmcoleco-rpi4.img`, `bm2600pad-rpi4.img`, `fbneofullpad-rpi4.img`, plus `armstub8-rpi4.bin` and Pi 4 firmware).
- Added **GeeekPi DeskPi Lite (`DP-0009`) 2 front USB 2.0 port** support using the exact same dual-xHCI architecture as `BM800Pad` (`bm800rpi4`): `src/patches/circle_pi4_dual_xhci_patch.diff` (including Pi 4 internal xHCI 1.10 hub/endpoint context configuration and USB power-domain fallback fixes from `BM800Pad` `bb8c66f`), simultaneous external PCIe/VL805 xHCI + internal BCM2711 USB-C xHCI initialization with hot-plug in the Boot Menu, all in-repo emulators, `BM800Pad` (`main` `bm800rpi4`), and source-built `BMC64` (`build_bmc64.sh` + `src/patches/bmc64_pi4_dual_xhci_patch.diff`), with `otg_mode=1` enabled by default in `config.txt` and `tryboot.txt`.
- Enabled Raspberry Pi 4 **UART4** (GPIO 8/9, `init_uart_clock=48000000`) RP2040-Zero 4-paddle bridge support with UART clock guard and immediate startup log flushing across `BM2600Pad` and `FBNeoFullPad`.

## Unreleased (main / Pi 5)
- Removed the standalone Pi 4 / Pi 5 `BM7800` build (`bm7800-sdcard-pi4-pi5`, Pi 4 firmware/build matrix, `docs/PI4.md`, and `build_multiboot_sdcard.sh`) so the 6-system Raspberry Pi 5 **RPIMultiEmu** suite (`./build_sdcard.sh`, `build/sdcard/`, `rpimultiemu-pi5`) is the sole main build (keeping `BM7800` as System 1 inside RPIMultiEmu).
- Replaced `BMFBNeo` and `BMFBNeoFull` with **FBNeoFullPad** (`fbneofullpad-rpi5.img`, `cmdline-fbneofullpad.txt`, `SD:/fbneofullpad.cfg`, `/fbneofullpad/{bios,roms,states,saves,configs}`) as the 6th Boot Menu system, integrating the full `libretro/FBNeo` `Makefile.all` driver set with native Raspberry Pi 5 Dual DE-9 GPIO joysticks, RP2040-Zero UART3 4-player paddles, hot-plug joystick/paddle auto-detection, dynamic FBNeo `Mouse (ball only)` / `Classic` port switching, full 4-player USB gamepads with dual analog sticks, Live Controller & 4-Paddle Test OSD, per-game configuration overrides (`/fbneofullpad/configs/<romname>.cfg`, pre-seeded with `warlords.cfg`), and PC `fbneofullpad_test` unit tests.
- Replaced `BM2600` with **BM2600Pad** (`bm2600pad-rpi5.img`, `cmdline-bm2600pad.txt`, `SD:/bm2600pad.cfg`), adding native Raspberry Pi 5 RP2040-Zero UART3 (`GPIO 8/9`, 921,600 baud) 4-paddle support, per-port GPIO joystick/paddle auto-detection (`joy1_mode=auto`, `joy2_mode=auto`), direct Stella `Paddles::setDirectResistance()` integration, configurable paddle sweep ranges, a Live Controller & Paddle Test OSD screen, and PC `bm2600pad_test` unit tests.
- Renamed the multi-system project from BM7800 to **RPIMultiEmu** (keeping `BM7800` as the name of the Atari 7800 emulator core alongside `BM800Pad`, `BMC64`, `BMColeco`, `BM2600Pad`, and `BMFBNeo`).

## 0.1.0
- Initial release of BM7800 for Raspberry Pi 4 (B/400) and Raspberry Pi 5 (5/500/500+).
- Lean offline 64-bit bare-metal Circle kernel adapted from `aminch/bma800xl` with KMS exact refresh-rate locking (59.92 Hz NTSC / 49.86 Hz PAL), V3D 4.2 & 7.1 GPU CRT shaders, ARM NEON fallback, HDMI/headphone audio, and Pi 5 fan control.
- Integrated ProSystem + BupBoop Atari 7800 core with A78 v3/v4 header parsing, SuperGame 256K/512K bankswitching, Bankset split CPU/MARIA ROM support, XM 128KB banked RAM, POKEY (`$4000`/`$0450`/`$0440`/`$0800`) + `RANDOM`, and BIOS save-state bounds fix.
- Added embedded 8x8 bitmap OSD menu, SD + USB stick cartridge browser, 10 save-state slots, DC-blocked VSync-locked audio resampler, and 2-button ProLine GPIO joystick support.
- Added GitHub Actions CI workflow and PC host/KMS/scaler unit tests.
