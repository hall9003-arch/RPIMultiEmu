# Third-Party Software & Acknowledgements (RPIMultiEmu — Raspberry Pi 5)

**RPIMultiEmu** integrates bare-metal Raspberry Pi 5 host code, a 6-system Boot Menu, and 6 retro emulator cores. Third-party components remain subject to their respective copyright and license terms. Original copyright, license, and modification notices are retained in source files, and full license texts are bundled in [`sdcard/licenses/`](../sdcard/licenses/) (copied to `/licenses/` on the SD card).

---

## Host Engine, Boot Menu & Bare-Metal Runtime

- **RPIMultiEmu Host Layer & Boot Menu** (Copyright © 2026 hall9003-arch) — Adapted from **[BMA800XL](https://github.com/aminch/bma800xl)** (Copyright © 2026 aminch) and **[BMC64](https://github.com/randyrossi/bmc64)** (Copyright © Randy Rossi and contributors). Licensed under **GNU GPL v3.0 or later** ([`LICENSE`](../LICENSE)), with Circle/BMC64-derived kernel template files (`src/main.cpp`, `src/kernel.cpp`, `src/kernel.h`) retaining **Apache License 2.0** headers ([`sdcard/licenses/Apache-2.0.txt`](../sdcard/licenses/Apache-2.0.txt)).
- **[Circle](https://github.com/rsta2/circle)** (Copyright © Rene Stange) and **[circle-stdlib](https://github.com/smuehlst/circle-stdlib)** (v21, Circle `Step51.1.1`; Copyright © Stephan Mühlstrasser) — Bare-metal Raspberry Pi runtime, USB host stack, and newlib C library. Licensed under **GNU GPL v3.0 or later**. RPIMultiEmu applies `src/patches/circle_*.diff` (Logitech Bolt keyboard, `sysconfig.h`, and Pi 5 BCM2712 DWC2 USB-C OTG host support alongside RP1 xHCI).
- **newlib & libgloss** (via `circle-stdlib`) — Permissive BSD/MIT aggregate notices in [`sdcard/licenses/newlib.txt`](../sdcard/licenses/newlib.txt) and [`sdcard/licenses/libgloss.txt`](../sdcard/licenses/libgloss.txt).
- **[FatFs](http://elm-chan.org/fsw/ff/)** (Copyright © ChaN, via Circle `addon/fatfs`) — Generic FAT filesystem module ([`sdcard/licenses/FatFs.txt`](../sdcard/licenses/FatFs.txt)).
- **GCC Runtime Library** ([Arm GNU Toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads) 15.2.rel1) — Linked under **GNU GPL v3.0 with GCC Runtime Library Exception 3.1** ([`sdcard/licenses/GCC-Runtime.txt`](../sdcard/licenses/GCC-Runtime.txt)).
- **[crt-pi](https://github.com/libretro/glsl-shaders)** (Copyright © 2015–2016 davej, via BMC64 / BMA800XL) — CRT scanline and curvature shader on ARM (`src/av/scaler.cpp`) and V3D 7.1 GPU (`src/v3d/`). Licensed under **GNU GPL v2.0 or later** ([`sdcard/licenses/crt-pi.txt`](../sdcard/licenses/crt-pi.txt), [`sdcard/licenses/GPL-2.0.txt`](../sdcard/licenses/GPL-2.0.txt)).
- **Linux Kernel V3D / BCM2835 Power Driver** ([Raspberry Pi Linux](https://github.com/raspberrypi/linux/tree/rpi-6.18.y), `rpi-6.18.y`, Broadcom / Raspberry Pi) — GPU driver references adapted into `src/v3d/` under **GNU GPL v2.0 or later** ([`sdcard/licenses/Linux-V3D.txt`](../sdcard/licenses/Linux-V3D.txt)).
- **[Mesa 3D V3D Drivers](https://mesa3d.org/)** (Broadcom / Raspberry Pi Ltd / Intel / Rob Clark / Collabora) — V3D 7.1 packet layouts and driver references adapted into `src/v3d/` under the **MIT License** ([`sdcard/licenses/Mesa-MIT.txt`](../sdcard/licenses/Mesa-MIT.txt)).
- **Raspberry Pi 5 Device Trees & Overlays** (`bcm2712-rpi-5-b.dtb`, `bcm2712d0-rpi-5-b.dtb`, `bcm2712-rpi-500.dtb`, `overlays/bcm2712d0.dtbo`) — From the [Raspberry Pi Linux kernel](https://github.com/raspberrypi/linux); see [`sdcard/firmware/COPYING.linux`](../sdcard/firmware/COPYING.linux).
- **Wi-Fi Firmware** — Staged from BM800Pad / BMC64 (`RPi-Distro/firmware-nonfree`) with its Broadcom, Cypress, and Synaptics licenses in `/firmware/`.

---

## Emulator Cores

### 1. Atari 7800 ProSystem (`BM7800`)
- **[ProSystem](https://github.com/libretro/prosystem-libretro)** — Copyright © 2003–2005 Greg Stanton and libretro contributors. Licensed under **GNU GPL v2.0 or later** ([`sdcard/licenses/ProSystem.txt`](../sdcard/licenses/ProSystem.txt), [`sdcard/licenses/GPL-2.0.txt`](../sdcard/licenses/GPL-2.0.txt)). Modified in 2026 (`Cartridge.c`, `Memory.c`, `ProSystem.c`) for A78 v3/v4 headers, SuperGame 256K/512K, Bankset ROMs, and XM 128KB banked RAM.
- **PokeySound & TiaSound** (`third_party/prosystem/core/Pokey.c`, `Tia.c`) — Copyright © 1997 Ron Fries (**GNU Library General Public License v2.0**).
- **libretro `boolean.h`** (`third_party/prosystem/core/boolean.h`) — Copyright © 2010–2015 The RetroArch team (**MIT License**).
- **BupBoop / CoreTone** (`third_party/prosystem/bupboop/`) — Copyright © 2015–2016 Osman Celimli (**zlib License**; [`sdcard/licenses/BupBoop.txt`](../sdcard/licenses/BupBoop.txt)).

### 2. Atari 800XL / XE / 5200 (`BM800Pad`)
- **[BM800Pad](https://github.com/hall9003-arch/BM800Pad)** (`main` branch, `bm800rpi5` target, built via `build_bm800pad.sh`) — Fork of **[BMA800XL](https://github.com/aminch/bma800xl)** by aminch (GPL-3.0-or-later) and **[BMC64](https://github.com/randyrossi/bmc64)** by Randy Rossi.
- Powered by **[atari800](https://github.com/atari800/atari800)** (Copyright © David Firth and the Atari800 Development Team, GPL-2.0-or-later), **AltirraOS & Altirra BASIC** (Avery Lee), **Mbed TLS**, **zlib**, and **libpng**. Full BM800Pad license notices are merged into `/licenses/` (`README-BM800Pad.txt`).

### 3. Commodore 64 (`BMC64`)
- **[BMC64](https://github.com/randyrossi/bmc64)** (tag `v5.7.0`, built from source via `build_bmc64.sh` with `src/patches/bmc64_pi5_usb_otg_patch.diff` and `src/patches/circle_pi5_usb_otg_patch.diff`) — Copyright © Randy Rossi and contributors (**GNU GPL v3.0 or later** / **Apache-2.0**).
- **[VICE](https://vice-emu.sourceforge.io/)** — Copyright © The VICE Team (**GNU GPL v2.0 or later**). See [`sdcard/licenses/BMC64-VICE.txt`](../sdcard/licenses/BMC64-VICE.txt) and `/licenses/README-BMC64.txt`.

### 4. ColecoVision (`BMColeco`)
- **[Gearcoleco](https://github.com/drhelius/Gearcoleco)** (`third_party/gearcoleco/`) — Copyright © 2021 Ignacio Sanchez (**GNU GPL v3.0 or later**; [`sdcard/licenses/Gearcoleco.txt`](../sdcard/licenses/Gearcoleco.txt)).
- **Blip_Buffer / Sms_Snd_Emu** — Copyright © 2003–2007 Shay Green (**GNU LGPL v2.1 or later**; [`sdcard/licenses/Blip_Buffer.txt`](../sdcard/licenses/Blip_Buffer.txt)).
- **miniz** — Public Domain / **MIT License** by Rich Geldreich / RAD Game Tools / Valve Software ([`sdcard/licenses/miniz.txt`](../sdcard/licenses/miniz.txt)).

### 5. Atari 2600 VCS (`BM2600Pad`)
- **[BM2600Pad](https://github.com/hall9003-arch/BM2600Pad)** port layer (`src/a2600/`, GPL-3.0-or-later) powered by **[Stella](https://stella-emu.github.io/)** (`stella2014-libretro`: <https://github.com/libretro/stella2014-libretro>) — Copyright © 1995–2014 Bradford W. Mott, Stephen Anthony, and the Stella Team (**GNU GPL v2.0 or later**; [`sdcard/licenses/Stella.txt`](../sdcard/licenses/Stella.txt), [`sdcard/licenses/GPL-2.0.txt`](../sdcard/licenses/GPL-2.0.txt)). Modified in 2026 (`Console.cxx`, `Console.hxx`, `Paddles.cxx`, `Paddles.hxx`) for direct CX30 paddle resistance injection.
- Embedded Stella components: **Thumbulator** ARM7TDMI interpreter (David Welch / Stella Team), **ScummVM `Array.hxx`** (Copyright © 2002–2004 The ScummVM project, GPL-2.0-or-later), and **MD5** derived from the **RSA Data Security, Inc. MD5 Message-Digest Algorithm** (Copyright © 1991–2, RSA Data Security, Inc.). Uses **miniz** (**MIT License**; [`sdcard/licenses/miniz.txt`](../sdcard/licenses/miniz.txt)).

### 6. FinalBurn Neo Full + Paddles (`FBNeoFullPad`)
- **[FinalBurn Neo](https://github.com/libretro/FBNeo)** (`libretro/FBNeo`, pinned commit `9ca62cec02f6b9a59213bfb510ab42951c1d27a3`, fetched and patched for `-fno-exceptions` via `get_fbneo.sh`) — Copyright © 2004–2025 Team FB Neo, based on **Final Burn** (Copyright © 2001 Dave), incorporating **MAME** CPU/sound cores and drivers (Copyright © 1997–2022 MAMEdev / Nicola Salmoria), **libspng** (BSD-2-Clause), **LZMA SDK**, **zlib**, **dr_libs**, and **RetroArch `libretro.h`** (MIT). See [`sdcard/licenses/FBNeo.txt`](../sdcard/licenses/FBNeo.txt) for the full verbatim FBNeo license.
- **License Compatibility & Redistribution Notice:** FinalBurn Neo's license prohibits commercial use, monetization, and soliciting donations. Because those restrictions are additional restrictions incompatible with **GNU GPL v3.0** (used by Circle and the RPIMultiEmu host layer) for binary distribution, `fbneofullpad-rpi5.img` is intended for **personal, non-commercial self-builds from source** and must not be sold, monetized, or used to solicit donations.

---

## Corresponding Source Code

Complete corresponding source code for RPIMultiEmu (including all patches, Makefiles, and build scripts) is available at:

- **RPIMultiEmu (Pi 5 `main` branch):** <https://github.com/hall9003-arch/RPIMultiEmu>
- **RPIMultiEmu (Pi 4 `rpi4` branch):** <https://github.com/hall9003-arch/RPIMultiEmu/tree/rpi4>
- **BM800Pad:** <https://github.com/hall9003-arch/BM800Pad>
- **BM2600Pad:** <https://github.com/hall9003-arch/BM2600Pad>
- **BMC64:** <https://github.com/randyrossi/bmc64>
- **BMA800XL:** <https://github.com/aminch/bma800xl>
- **circle-stdlib / Circle:** <https://github.com/smuehlst/circle-stdlib> / <https://github.com/rsta2/circle>
- **FinalBurn Neo:** <https://github.com/libretro/FBNeo>
