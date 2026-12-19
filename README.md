# RPIMultiEmu — Bare-Metal Retro Multi-Emulator for Raspberry Pi

**RPIMultiEmu** is a fast-booting, low-latency, bare-metal multi-system retro emulator suite for **Raspberry Pi 5** (5, 500, 500+), with standalone **BM7800** (Atari 7800) support for both **Raspberry Pi 4** (4 B, 400) and **Raspberry Pi 5**.

It is built on the Raspberry Pi 4 & 5 bare-metal display, GPU shader, audio, and Circle engine pioneered by **[aminch/bma800xl](https://github.com/aminch/bma800xl)** (and **BMC64**) — with no underlying Linux OS, no networking bloat, and ~1-second boot time.

---

## 7-System Bare-Metal Multi-Boot SD Card (Raspberry Pi 5)

Combine **7 bare-metal retro emulators** onto a single **Raspberry Pi 5** (5, 500, 500+) FAT32 SD card with an instant-boot graphical **RPIMultiEmu Boot Menu**:

1. **Atari 7800 ProSystem (`BM7800`)** — ProSystem + BupChip (`bm7800-rpi5.img`) -> `/atari7800/{bios,roms,states}`
2. **Atari 800XL / XE / 5200 ([BM800Pad](https://github.com/hall9003-arch/BM800Pad))** — atari800 + AltirraOS with NTSC default & GPIO joystick/paddle auto-detection (`bm800pad-rpi5.img`, built from `hall9003-arch/BM800Pad` `experiment` and configured with `gpio_joysticks=1 joy1_mode=auto joy2_mode=auto root=/atari800`) -> `/atari800/{ROM,disks,programs,carts,tapes,states}`
3. **Commodore 64 ([BMC64](https://github.com/randyrossi/bmc64))** — VICE bare-metal (`bmc64-rpi5.img`, configured via `settings.txt` `dir_convention=1`) -> `/C64/{bios,disks,carts,tapes,prg,snapshots}` (place `kernal`, `basic`, `chargen`, and recommended `d1541II` — or VICE 3.x `.bin` names — in `/C64/bios/`; the Boot Menu automatically syncs them for BMC64)
4. **ColecoVision (`BMColeco`)** — **[Gearcoleco](https://github.com/drhelius/Gearcoleco)** Z80 + TMS9918A/F18A + SN76489/SGM (`bmcoleco-rpi5.img`) with KMS exact refresh lock, V3D CRT shaders, virtual keypad, and USB mouse spinner -> `/coleco/{bios,roms,states}`
5. **Atari 2600 VCS (`BM2600Pad`)** — **[Stella](https://stella-emu.github.io/)** 6507 + TIA + ARM7TDMI Thumbulator (`bm2600pad-rpi5.img`, configured with `gpio_joysticks=1 joy1_mode=auto joy2_mode=auto`) with native **BM800Pad-compatible DE-9 GPIO joysticks & Waveshare RP2040-Zero UART3 4-paddle support**, hot-plug joystick/paddle auto-detection, live Controller & Paddle Test OSD, KMS VSync lock, V3D CRT shaders, DC-blocked DRC audio, USB mouse paddle fallback, console switches, and `.a26`/`.bin`/`.rom`/`.zip` support -> `/atari2600/{roms,states}` (no BIOS required)
6. **FinalBurn Neo Arcade (`BMFBNeo`)** — **[FinalBurn Neo](https://github.com/libretro/FBNeo)** libretro arcade core (`bmfbneo-rpi5.img`) covering Capcom CPS-1/2/3, SNK Neo Geo, Konami, Sega, Taito, Namco/Galaxian, Atari, Midway, Data East, Irem, Cave, Toaplan, Psikyo, PGM/PGM2, and Pre/Post-90s arcade boards with 16-bit RGB565 + V3D CRT shaders, vertical/TATE rotation, 6-button 4-player USB gamepad support, and DC-blocked DRC audio -> `/fbneo/{bios,roms,states,saves}`
7. **MAME 2003 Arcade (`BMMAME2003`)** — **[MAME 2003 (0.78)](https://github.com/libretro/mame2003-libretro)** libretro arcade core (`bmmame2003-rpi5.img`) covering 4,700+ classic arcade ROM sets (including vector games, trackball/spinner/dial titles, Midway, Namco, Atari, Williams, Capcom, Neo Geo, Sega, Konami, Taito, and more) with 16-bit RGB565 + V3D CRT shaders, vertical/TATE rotation, 4-way joystick emulation, internal MAME DIP/remap menu (`Tab` or OSD), 6-button 4-player USB gamepad + mouse support, and DC-blocked DRC audio -> `/mame2003/{bios,roms,states,saves}`

- Normal power-on boots `bootmenu-rpi5.img` on Raspberry Pi 5.
- Choose any system via keyboard (`1`–`7` or arrows + Enter), USB gamepad, or GPIO Port 1 joystick (with an optional auto-boot countdown saved in `bootmenu.cfg`).
- Uses Raspberry Pi 5 native one-shot **`tryboot`** (`0x00038064` + `tryboot.txt`) for a 100% clean bare-metal reset into the selected emulator. Selecting **Reboot** in any emulator automatically returns to the Boot Menu.
- Build locally with `./build_multiboot_sdcard.sh` (automatically builds **BM800Pad** from source via `./build_bm800pad.sh`, or pass `--bm800pad-dir` / `--bm800pad-zip`), or download the **`rpimultiemu-pi5`** artifact from GitHub Actions.

---

## Core Engine Features

- **Raspberry Pi 4 & 5 Native 64-bit Bare Metal**
  - `kernel_2712.img` (and Pi 5 multi-boot kernels) for Pi 5 / Pi 500 / Pi 500+ (with automatic Pi 5 fan control)
  - `kernel8-rpi4.img` (+ `armstub8-rpi4.bin`) for standalone BM7800 on Pi 4 B / Pi 400
- **Exact Refresh-Rate Lock (Zero Stutter)**
  - Direct bare-metal KMS/HVS HDMI driver (`src/kms/pi4/`, `src/kms/pi5/`) sets the display refresh rate to match authentic console timing (e.g., **59.92 Hz NTSC** / **49.86 Hz PAL** for Atari 7800).
  - VSync-locked frame pacing with DC-blocked, drift-compensated 48 kHz HDMI / headphone audio resampling.
- **Hardware-Accelerated V3D GPU CRT Shaders**
  - Bare-metal V3D 4.2 (Pi 4) and V3D 7.1 (Pi 5) `crt-pi` scanline, smooth scaling, and curvature shaders (`src/v3d/`), with multi-core ARM NEON fallback (`src/av/scaler.cpp`).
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
  - **2-button Atari 7800 ProLine GPIO joysticks** (backwards-compatible with standard 1-button BMC64/BMA800XL GPIO Config 1 wiring).

---

## Standalone BM7800 SD Card Layout (Pi 4 & Pi 5)

To run standalone **BM7800** on Raspberry Pi 4 or Pi 5, copy the contents of `build/sdcard/` (produced by `./build_sdcard.sh` or downloaded from the `bm7800-sdcard-pi4-pi5` GitHub Actions artifact) to the root of a **FAT32-formatted SD card**:

```text
/
├── kernel8-rpi4.img       # Pi 4 B / Pi 400 kernel
├── armstub8-rpi4.bin      # Pi 4 64-bit ARM stub
├── kernel_2712.img        # Pi 5 / Pi 500 / Pi 500+ kernel
├── start4.elf, fixup4.dat, bcm2711-*.dtb, bcm2712-*.dtb, overlays/
├── config.txt             # Pi 4/5 firmware boot configuration
├── cmdline.txt            # Boot options (e.g. fast=true crt_shader=1)
├── bm7800.cfg             # Created automatically when saving from OSD menu
└── atari7800/
    ├── roms/              # Place .a78, .bin, .cdf cartridges here
    ├── bios/              # Optional: 7800 BIOS (U).rom / 7800 BIOS (E).rom
    └── states/            # Save states (.s0 - .s9)
```

---

## Quick Build (Linux / WSL2 / GitHub Actions)

See [docs/BUILDING.md](docs/BUILDING.md) for full details.

```bash
# Build the Pi 5 7-system RPIMultiEmu multi-boot SD card in build/sdcard-multiboot/
./build_multiboot_sdcard.sh

# Or build standalone BM7800 kernels (Pi 4 & Pi 5) + stage build/sdcard/
./build_sdcard.sh
./build_sdcard.sh pi4
./build_sdcard.sh pi5
```

Pushing this repository to GitHub automatically runs the PC unit tests and compiles both the Pi 5 multi-boot artifact (`rpimultiemu-pi5`) and the standalone Pi 4 & Pi 5 BM7800 artifact (`bm7800-sdcard-pi4-pi5`) via [`.github/workflows/build.yml`](.github/workflows/build.yml).

---

## Documentation

- [User Guide & Controls (including GPIO 2-button ProLine wiring)](docs/USER_GUIDE.md)
- [Atari 2600 GPIO Joystick & 4-Paddle Technical Spec (`BM2600Pad`)](docs/PADDLE_INTEGRATION.md)
- [Building RPIMultiEmu](docs/BUILDING.md)
- [Raspberry Pi 4 B / Pi 400 Notes](docs/PI4.md)
- [Raspberry Pi 5 / Pi 500 / Pi 500+ Notes](docs/PI5.md)

## Credits & Licensing

RPIMultiEmu's host layer, Boot Menu, and port code are licensed under **GNU GPL v3.0 or later** (see [LICENSE](LICENSE)); files derived from Circle/BMC64 kernel templates retain their **Apache-2.0** headers ([sdcard/licenses/Apache-2.0.txt](sdcard/licenses/Apache-2.0.txt)). Full third-party license texts are bundled in [`sdcard/licenses/`](sdcard/licenses/).

- **Bare-metal Pi 4 & 5 Engine**: Circle kernel integration, KMS/HVS display driver, V3D CRT shaders, and audio engine adapted from **[BMA800XL](https://github.com/aminch/bma800xl)** by aminch and **[BMC64](https://github.com/randyrossi/bmc64)** by Randy Rossi (GPL-3.0+ / Apache-2.0), using **crt-pi** by davej (GPL-2.0+), Linux V3D/VC4 kernel references (Broadcom / Raspberry Pi, GPL-2.0+), and Mesa V3D references (MIT).
- **Atari 7800 (`BM7800`)**: **[ProSystem](https://github.com/libretro/prosystem-libretro)** by Greg Stanton and contributors (GPL-2.0+), plus **BupBoop / CoreTone** by Osman Celimli (zlib license).
- **Atari 800XL / XE / 5200 (`BM800Pad`)**: **[BM800Pad](https://github.com/hall9003-arch/BM800Pad)** (Pi 5 NTSC-default fork of BMA800XL, GPL-3.0+), powered by **atari800** (GPL-2.0+) and **AltirraOS** by Avery Lee.
- **Commodore 64 (`BMC64`)**: **[BMC64](https://github.com/randyrossi/bmc64)** by Randy Rossi and **VICE** by the VICE Team (GPL-2.0+ / GPL-3.0).
- **ColecoVision (`BMColeco`)**: **[Gearcoleco](https://github.com/drhelius/Gearcoleco)** by Ignacio Sanchez (GPL-3.0+), including **Blip_Buffer / Sms_Snd_Emu** by Shay Green (LGPL-2.1+) and **miniz** by Rich Geldreich / RAD Game Tools / Valve Software (MIT).
- **Atari 2600 (`BM2600Pad`)**: **[BM2600Pad](https://github.com/hall9003-arch/BM2600Pad)** / **[Stella](https://stella-emu.github.io/)** (`stella2014-libretro`) by Bradford W. Mott, Stephen Anthony, and the Stella Team (GPL-2.0), including **Thumbulator** (David Welch / Stella Team) and **miniz** (MIT), with native Dual DE-9 GPIO joystick & RP2040-Zero UART3 4-paddle integration.
- **FinalBurn Neo Arcade (`BMFBNeo`)**: **[FinalBurn Neo](https://github.com/libretro/FBNeo)** (`libretro/FBNeo`) by the FinalBurn Neo Team, incorporating MAME CPU/sound cores and drivers under the non-commercial FBNeo / MAME license (see [sdcard/licenses/FBNeo.txt](sdcard/licenses/FBNeo.txt)). *Note: Because FBNeo's license includes non-commercial and no-donation restrictions that conflict with GPL-3.0 binary redistribution, `bmfbneo-rpi5.img` is intended for personal/non-commercial self-builds from source and must not be sold or monetized.*
- **MAME 2003 Arcade (`BMMAME2003`)**: **[MAME 2003 (0.78)](https://github.com/libretro/mame2003-libretro)** (`libretro/mame2003-libretro`) by Nicola Salmoria, The MAME Team, and the Libretro MAME 2003 Team under the non-commercial MAME 0.78 license (see [sdcard/licenses/MAME2003.txt](sdcard/licenses/MAME2003.txt)). *Note: Because the MAME 0.78 license includes non-commercial restrictions that conflict with GPL-3.0 binary redistribution, `bmmame2003-rpi5.img` is intended for personal/non-commercial self-builds from source and must not be sold or monetized.*
- **Bare-Metal Runtime & Firmware**: Built on **[Circle](https://github.com/rsta2/circle)** by Rene Stange (GPL-3.0+), **[circle-stdlib](https://github.com/smuehlst/circle-stdlib)** by Stephan Muehlstrasser (GPL-3.0+ / newlib / libgloss / GCC Runtime Library Exception), **FatFs** by ChaN, and Raspberry Pi firmware/device trees ([`COPYING.linux`](sdcard/firmware/COPYING.linux), [`LICENCE.broadcom`](sdcard/firmware/LICENCE.broadcom)).
