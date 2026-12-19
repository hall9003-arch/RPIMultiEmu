RPIMultiEmu Third-Party Licenses & Credits
==========================================

RPIMultiEmu incorporates open-source software under the following licenses:

Host Engine & Boot Menu
-----------------------
- RPIMultiEmu host layer, KMS/V3D/audio/input drivers, and Boot Menu
  (adapted from BMA800XL by aminch <https://github.com/aminch> and BMC64 by
  Randy Rossi <https://github.com/randyrossi/bmc64>):
  GNU GPL v3.0 or later (see /LICENSE.txt) and Apache 2.0 (Apache-2.0.txt)
- Circle & circle-stdlib (Rene Stange / Stephan Muehlstrasser):
  GNU GPL v3.0 or later (/LICENSE.txt), FatFs (ChaN), newlib (newlib.txt),
  libgloss (libgloss.txt), GCC Runtime Library Exception (GCC-Runtime.txt)
- crt-pi CRT shader (davej):
  GNU GPL v2.0 or later (crt-pi.txt, GPL-2.0.txt)
- Linux V3D / VC4 kernel references (Broadcom / Raspberry Pi):
  GNU GPL v2.0 or later (Linux-V3D.txt, GPL-2.0.txt)
- Mesa V3D driver references (Broadcom / Raspberry Pi / Intel / Rob Clark):
  MIT License (Mesa-MIT.txt)
- Raspberry Pi 4 & 5 firmware and device trees:
  See /COPYING.linux (Pi 4 & Pi 5) and /LICENCE.broadcom (Pi 4)

Emulator Cores
--------------
- BM7800 — ProSystem Atari 7800 emulator core (Greg Stanton / libretro):
  GNU GPL v2.0 or later (ProSystem.txt, GPL-2.0.txt)
- BM7800 — BupBoop / CoreTone audio engine (Osman Celimli):
  zlib License (BupBoop.txt)
- BM800Pad (Pi 5 multi-boot) — Atari 800XL / XE / 5200 emulator
  (hall9003-arch/BM800Pad, based on BMA800XL by aminch, atari800 by the
  Atari800 Development Team, and AltirraOS by Avery Lee):
  GNU GPL v3.0 / GPL v2.0+ (see README-BM800Pad.txt if present)
- BMC64 (Pi 5 multi-boot) — Commodore 64 emulator
  (Randy Rossi / VICE Team):
  GNU GPL v2.0+ / GPL v3.0 (see README-BMC64.txt if present)
- BMColeco — Gearcoleco ColecoVision emulator core (Ignacio Sanchez):
  GNU GPL v3.0 or later (Gearcoleco.txt)
  Includes Blip_Buffer / Sms_Snd_Emu (Shay Green, LGPL v2.1+; Blip_Buffer.txt)
  and miniz (Rich Geldreich / RAD Game Tools / Valve Software, MIT; miniz.txt)
- BM2600Pad — Stella Atari 2600 VCS emulator core (stella2014-libretro by
  Bradford W. Mott, Stephen Anthony, and the Stella Team; Thumbulator ARM
  interpreter by David Welch / Stella Team) with Dual DE-9 GPIO joystick &
  RP2040-Zero 4-paddle support:
  GNU GPL v2.0 (Stella.txt, GPL-2.0.txt)
  Uses miniz (Rich Geldreich / RAD Game Tools / Valve Software, MIT; miniz.txt)
- BMFBNeo — FinalBurn Neo arcade emulator core (libretro/FBNeo by the
  FinalBurn Neo Team, incorporating MAME CPU/sound cores and drivers):
  Non-commercial FBNeo / MAME license (see FBNeo.txt)
- BMMAME2003 — MAME 2003 (0.78) arcade emulator core (libretro/mame2003-libretro
  by Nicola Salmoria, The MAME Team, and the Libretro MAME 2003 Team):
  Non-commercial MAME 0.78 license (see MAME2003.txt)

Corresponding Source Code
-------------------------
Complete corresponding source code for RPIMultiEmu (including Circle patches
and build scripts) is available at:
  https://github.com/hall9003-arch/RPIMultiEmu

Upstream sources for multi-boot external kernels:
  - BM800Pad: https://github.com/hall9003-arch/BM800Pad
  - BMC64:    https://github.com/randyrossi/bmc64
  - FBNeo:    https://github.com/libretro/FBNeo
  - MAME2003: https://github.com/libretro/mame2003-libretro
  - Circle:   https://github.com/smuehlst/circle-stdlib
