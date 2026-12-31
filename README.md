# RPIMultiEmu — Bare-Metal Retro Multi-Emulator for Raspberry Pi 4

**RPIMultiEmu (`rpi4` branch)** is a fast-booting, low-latency, bare-metal multi-system retro emulator suite for **Raspberry Pi 4** (Pi 4 B and Pi 400), including full **GeeekPi DeskPi Lite (`DP-0009`) 2 front USB 2.0 port** support (all 6 USB ports active simultaneously).

It is built on the Raspberry Pi 4 bare-metal display, GPU shader, audio, dual-xHCI USB, and Circle engine pioneered by **[aminch/bma800xl](https://github.com/aminch/bma800xl)**, **[hall9003-arch/BM800Pad](https://github.com/hall9003-arch/BM800Pad)**, and **BMC64** — with no underlying Linux OS, no networking bloat, and ~1-second boot time.

---

## 6-System Bare-Metal Multi-Boot SD Card (Raspberry Pi 4)

Combine **6 bare-metal retro emulators** onto a single **Raspberry Pi 4** (Pi 4 B / Pi 400) FAT32 SD card with an instant-boot graphical **RPIMultiEmu Boot Menu**:

1. **Atari 7800 ProSystem (`BM7800`)** — ProSystem + BupChip (`bm7800-rpi4.img`) -> `/atari7800/{bios,roms,states}`
2. **Atari 800XL / XE / 5200 ([BM800Pad](https://github.com/hall9003-arch/BM800Pad))** — atari800 + AltirraOS with NTSC default, DeskPi Lite dual-xHCI front USB, & GPIO joystick/paddle auto-detection (`bm800pad-rpi4.img`, built from `hall9003-arch/BM800Pad` `main` `bm800rpi4` and configured with `gpio_joysticks=1 joy1_mode=auto joy2_mode=auto root=/atari800`) -> `/atari800/{ROM,disks,programs,carts,tapes,states}`
3. **Commodore 64 ([BMC64](https://github.com/randyrossi/bmc64))** — VICE bare-metal (`bmc64-rpi4.img`, built from source with Pi 4 dual-xHCI front USB support via `./build_bmc64.sh` and configured via `settings.txt` `dir_convention=1`) -> `/C64/{bios,disks,carts,tapes,prg,snapshots}` (place `kernal`, `basic`, `chargen`, and recommended `d1541II` — or VICE 3.x `.bin` names — in `/C64/bios/`; the Boot Menu automatically syncs them for BMC64)
4. **ColecoVision (`BMColeco`)** — **[Gearcoleco](https://github.com/drhelius/Gearcoleco)** Z80 + TMS9918A/F18A + SN76489/SGM (`bmcoleco-rpi4.img`) with KMS exact refresh lock, V3D 4.2 CRT shaders, virtual keypad, and USB mouse spinner -> `/coleco/{bios,roms,states}`
5. **Atari 2600 VCS (`BM2600Pad`)** — **[Stella](https://stella-emu.github.io/)** 6507 + TIA + ARM7TDMI Thumbulator (`bm2600pad-rpi4.img`, configured with `gpio_joysticks=1 joy1_mode=auto joy2_mode=auto`) with native **BM800Pad-compatible DE-9 GPIO joysticks & Waveshare RP2040-Zero UART4 4-paddle support**, hot-plug joystick/paddle auto-detection, live Controller & Paddle Test OSD, KMS VSync lock, V3D 4.2 CRT shaders, DC-blocked DRC audio, USB mouse paddle fallback, console switches, and `.a26`/`.bin`/`.rom`/`.zip` support -> `/atari2600/{roms,states}` (no BIOS required)
6. **FinalBurn Neo Full + Paddles (`FBNeoFullPad`)** — **[FinalBurn Neo](https://github.com/libretro/FBNeo)** full libretro build (`fbneofullpad-rpi4.img`, compiled with `Makefile.all` and configured with `gpio_joysticks=1 joy1_mode=auto joy2_mode=auto`) supporting the complete FBNeo romset (all Arcade boards plus Mega Drive/Genesis/32X/Sega CD, NES/FDS, SNES, Game Boy Advance, PC Engine/TG16/SuperGrafx/CD, Master System/Game Gear/SG-1000, ColecoVision, MSX1, ZX Spectrum, Fairchild Channel F, Bally Astrocade, Atari 2600, Neo Geo Pocket, and Neo Geo CD via `.zip`/`.7z`/`.chd`/`.cue`/`.ccd`/`.m3u`), with native **BM800Pad/BM2600Pad-compatible DE-9 GPIO joysticks & Waveshare RP2040-Zero UART4 4-player paddles**, hot-plug auto-detection, dynamic FBNeo `Mouse (ball only)` / `Classic` port switching, full 4-player USB gamepads (with dual analog sticks), live Controller & 4-Paddle Test OSD, TATE rotation, 16-bit RGB565 V3D 4.2 CRT shaders, and **per-game configs** (`/fbneofullpad/configs/<romname>.cfg`, pre-seeded with `warlords.cfg`) -> `/fbneofullpad/{bios,roms,states,saves,configs}`

- Normal power-on boots `bootmenu-rpi4.img` on Raspberry Pi 4 (with `armstub8-rpi4.bin` and `otg_mode=1`).
- Choose any system via keyboard (`1`–`6` or arrows + Enter), USB gamepad (on any of the 4 rear or 2 front DeskPi Lite USB ports), or GPIO Port 1 joystick (with an optional auto-boot countdown saved in `bootmenu.cfg`).
- Uses Raspberry Pi 4 native one-shot **`tryboot`** (`0x00038064` + `tryboot.txt`) for a 100% clean bare-metal reset into the selected emulator. Selecting **Reboot** in any emulator automatically returns to the Boot Menu.
- Build locally with `./build_sdcard.sh` (automatically builds **BM800Pad** `bm800rpi4` via `./build_bm800pad.sh` and **BMC64** dual-xHCI via `./build_bmc64.sh`, or pass `--bm800pad-dir`/`--bmc64-dir`), or download the **`rpimultiemu-pi4`** artifact from GitHub Actions.

---

## Core Engine Features

- **Raspberry Pi 4 Native 64-bit Bare Metal + GeeekPi DeskPi Lite Front USB**
  - Dedicated Pi 4 B / Pi 400 64-bit bare-metal kernels with Circle's `armstub8-rpi4.bin`.
  - Simultaneous **dual xHCI USB host controllers** (`src/patches/circle_pi4_dual_xhci_patch.diff` + `otg_mode=1` in `config.txt` / `tryboot.txt`): runs both the VL805 PCIe xHCI controller (4 rear USB-A ports) and the BCM2711 internal USB-C xHCI controller (2 front USB 2.0 ports on the **GeeekPi DeskPi Lite DP-0009** case) with hot-plug support across the Boot Menu and all 6 emulators (`BM7800`, `BM800Pad`, `BMC64`, `BMColeco`, `BM2600Pad`, and `FBNeoFullPad`).
- **Exact Refresh-Rate Lock (Zero Stutter)**
  - Direct bare-metal KMS/HVS HDMI driver (`src/kms/pi4/`) sets the display refresh rate to match authentic console timing (e.g., **59.92 Hz NTSC** / **49.86 Hz PAL** for Atari 7800).
  - VSync-locked frame pacing with DC-blocked, drift-compensated 48 kHz HDMI/headphone audio resampling.
- **Hardware-Accelerated V3D 4.2 GPU CRT Shaders**
  - Bare-metal V3D 4.2 `crt-pi` scanline, smooth scaling, and curvature shaders (`src/v3d/`), with multi-core ARM NEON fallback (`src/av/scaler.cpp`).
- **Enhanced ProSystem + BupBoop Atari 7800 Core (`BM7800`)**
  - Supports `.a78`, `.bin`, and `.cdf` images (including *Rikki & Vikki* SOUPER + BupChip audio).
  - Modern A78 v3/v4 header parsing: **POKEY** at `$4000`, `$0450`, `$0440`, `$0800` (with `RANDOM` register), **SuperGame 256K / 512K**, **Bankset ROMs** (split CPU / MARIA ROM banks), and **XM 128KB banked RAM**.
  - Optional NTSC/PAL 7800 BIOS support (`/atari7800/bios/`) and 10 save-state slots (`/atari7800/states/`).
- **Built-in OSD Menu & SD / USB Cartridge Browser**
  - Self-contained 8×8 bitmap OSD rendered directly into the framebuffer.
  - Browse games on the SD card or up to 3 hot-pluggable FAT32 USB flash drives (`USB:`, `USB2:`, `USB3:`).
  - Optional `cart=/atari7800/roms/game.a78` auto-boot straight into a single cartridge.
- **Authentic Retro Controls**
  - USB gamepads (up to 4 pads with automatic profile detection, optional **Dual-Stick mode** for *Robotron: 2084*, button/port swapping).
  - USB keyboards (including Logitech Bolt receiver patch) and USB mouse (paddles, spinner, trackball/lightgun).
  - **2-button Atari 7800 ProLine GPIO joysticks** (backwards-compatible with standard 1-button BMC64/BMA800XL GPIO Config 1 wiring) plus **RP2040-Zero UART4 4-paddle** support in `BM800Pad`, `BM2600Pad`, and `FBNeoFullPad`.

---

## SD Card Layout (Raspberry Pi 4)

Copy the contents of `build/sdcard/` (produced by `./build_sdcard.sh` or downloaded from the `rpimultiemu-pi4` GitHub Actions artifact) to the root of a **FAT32-formatted SD card**:

```text
/
├── bootmenu-rpi4.img          # RPIMultiEmu 6-system Boot Menu (default boot)
├── bm7800-rpi4.img            # Atari 7800 ProSystem
├── bm800pad-rpi4.img          # Atari 800XL / XE / 5200
├── bmc64-rpi4.img             # Commodore 64 (BMC64)
├── bmcoleco-rpi4.img          # ColecoVision (BMColeco)
├── bm2600pad-rpi4.img         # Atari 2600 VCS (BM2600Pad)
├── fbneofullpad-rpi4.img      # FinalBurn Neo Full + Paddles (FBNeoFullPad)
├── armstub8-rpi4.bin          # Circle 64-bit ARM stub for Pi 4
├── start4.elf, fixup4.dat     # Raspberry Pi 4 GPU firmware
├── bcm2711-*.dtb              # Raspberry Pi 4 device trees
├── config.txt, cmdline*.txt   # Pi 4 firmware (otg_mode=1) & per-system options
├── settings.txt, machines.txt # BMC64 configuration
├── atari7800/                 # roms/, bios/, states/
├── atari800/                  # ROM/, disks/, programs/, carts/, tapes/, states/
├── C64/                       # bios/, disks/, carts/, tapes/, prg/, snapshots/
├── coleco/                    # bios/, roms/, states/
├── atari2600/                 # roms/, states/
└── fbneofullpad/              # bios/, roms/, states/, saves/, configs/
```

---

## Quick Build (Linux / WSL2 / GitHub Actions)

See [docs/BUILDING.md](docs/BUILDING.md) for full details.

```bash
# Run PC unit tests, build all Pi 4 kernels + BM800Pad + BMC64 (all with dual-xHCI),
# and stage the complete 6-system SD card in build/sdcard/
./build_sdcard.sh

# Or build only the 5 in-repo Pi 4 kernels + armstub8-rpi4.bin into build/kernels/
./build_sdcard.sh --kernels-only
```

Pushing this repository to GitHub automatically runs the PC unit tests, compiles all Pi 4 kernels and BM800Pad (`bm800rpi4`), assembles and verifies the 6-system SD card, and publishes the **`rpimultiemu-pi4`** artifact via [`.github/workflows/build.yml`](.github/workflows/build.yml).

---

## Documentation

- [Raspberry Pi 4 / Pi 400 & GeeekPi DeskPi Lite Front USB Notes](docs/PI4.md)
- [User Guide & Controls (including GPIO 2-button ProLine wiring)](docs/USER_GUIDE.md)
- [GPIO Joystick & 4-Paddle Technical Spec (`BM2600Pad` & `FBNeoFullPad`)](docs/PADDLE_INTEGRATION.md)
- [Building RPIMultiEmu](docs/BUILDING.md)

## Credits & Licensing

RPIMultiEmu's host layer, Boot Menu, and port code are licensed under **GNU GPL v3.0 or later** (see [LICENSE](LICENSE)); files derived from Circle/BMC64 kernel templates retain their **Apache-2.0** headers ([sdcard/licenses/Apache-2.0.txt](sdcard/licenses/Apache-2.0.txt)). See [docs/THIRD_PARTY.md](docs/THIRD_PARTY.md) for complete attributions and corresponding source links; full third-party license texts are bundled in [`sdcard/licenses/`](sdcard/licenses/).

- **Bare-metal Pi 4 Engine**: Circle kernel integration, KMS/HVS display driver, V3D 4.2 CRT shaders, and audio engine adapted from **[BMA800XL](https://github.com/aminch/bma800xl)** by aminch and **[BMC64](https://github.com/randyrossi/bmc64)** by Randy Rossi (GPL-3.0+ / Apache-2.0), using **crt-pi** by davej (GPL-2.0+), Linux V3D/VC4 kernel references (Broadcom / Raspberry Pi, GPL-2.0+), and Mesa V3D references (MIT).
- **Atari 7800 (`BM7800`)**: **[ProSystem](https://github.com/libretro/prosystem-libretro)** by Greg Stanton and contributors (GPL-2.0+), including **PokeySound / TiaSound** by Ron Fries (LGPL-2.0), **libretro `boolean.h`** (MIT), and **BupBoop / CoreTone** by Osman Celimli (zlib license).
- **Atari 800XL / XE / 5200 (`BM800Pad`)**: **[BM800Pad](https://github.com/hall9003-arch/BM800Pad)** (`bm800rpi4` NTSC-default Pi 4 dual-xHCI fork of BMA800XL, GPL-3.0+), powered by **atari800** (GPL-2.0+), **AltirraOS & Altirra BASIC** by Avery Lee, **Mbed TLS**, **zlib**, and **libpng**.
- **Commodore 64 (`BMC64`)**: **[BMC64](https://github.com/randyrossi/bmc64)** by Randy Rossi (`v5.7.0`, patched with RPIMultiEmu's Pi 4 dual-xHCI front USB patches) and **VICE** by the VICE Team (GPL-2.0+ / GPL-3.0+ / Apache-2.0).
- **ColecoVision (`BMColeco`)**: **[Gearcoleco](https://github.com/drhelius/Gearcoleco)** by Ignacio Sanchez (GPL-3.0+), including **Blip_Buffer / Sms_Snd_Emu** by Shay Green (LGPL-2.1+) and **miniz** by Rich Geldreich / RAD Game Tools / Valve Software (MIT).
- **Atari 2600 (`BM2600Pad`)**: **[BM2600Pad](https://github.com/hall9003-arch/BM2600Pad)** / **[Stella](https://stella-emu.github.io/)** (`stella2014-libretro`) by Bradford W. Mott, Stephen Anthony, and the Stella Team (GPL-2.0+), including **Thumbulator** (David Welch / Stella Team), **ScummVM `Array.hxx`** (GPL-2.0+), **RSA Data Security, Inc. MD5 Message-Digest Algorithm**, and **miniz** (MIT), with native Dual DE-9 GPIO joystick & RP2040-Zero UART4 4-paddle integration.
- **FinalBurn Neo (`FBNeoFullPad`)**: **[FinalBurn Neo](https://github.com/libretro/FBNeo)** (`libretro/FBNeo`) by Team FB Neo, incorporating Final Burn (Dave) and MAME CPU/sound cores and drivers under the non-commercial FBNeo / MAME license (see [sdcard/licenses/FBNeo.txt](sdcard/licenses/FBNeo.txt)). *Note: Because FBNeo's license includes non-commercial and no-donation restrictions that conflict with GPL-3.0 binary redistribution, `fbneofullpad-rpi4.img` is intended for personal/non-commercial self-builds from source and must not be sold, monetized, or used to solicit donations.*
- **Bare-Metal Runtime & Firmware**: Built on **[Circle](https://github.com/rsta2/circle)** by Rene Stange (GPL-3.0+, including `armstub8-rpi4.bin`), **[circle-stdlib](https://github.com/smuehlst/circle-stdlib)** by Stephan Muehlstrasser (GPL-3.0+ / newlib / libgloss / GCC Runtime Library Exception 3.1), **FatFs** by ChaN, and Raspberry Pi 4 GPU firmware & device trees ([`LICENCE.broadcom`](sdcard/firmware/LICENCE.broadcom), [`COPYING.linux`](sdcard/firmware/COPYING.linux)).
