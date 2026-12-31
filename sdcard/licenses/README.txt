RPIMultiEmu Third-Party Licenses & Credits (Raspberry Pi 5)
===========================================================

RPIMultiEmu incorporates open-source software under the following licenses:

Host Engine, Boot Menu & Bare-Metal Runtime
-------------------------------------------
- RPIMultiEmu host layer, KMS/HVS/V3D/audio/input drivers, and Boot Menu
  (Copyright (C) 2026 hall9003-arch; adapted from BMA800XL by aminch
  <https://github.com/aminch/bma800xl> and BMC64 by Randy Rossi
  <https://github.com/randyrossi/bmc64>):
  GNU GPL v3.0 or later (see /LICENSE.txt) and Apache 2.0 (Apache-2.0.txt)
- Circle & circle-stdlib (Rene Stange / Stephan Muehlstrasser; v21 / Circle
  Step51.1.1, patched with Pi 5 BCM2712 DWC2 USB-C OTG host support):
  GNU GPL v3.0 or later (/LICENSE.txt), FatFs (ChaN; FatFs.txt), newlib
  (newlib.txt), libgloss (libgloss.txt), GCC Runtime Library Exception 3.1
  (Arm GNU Toolchain 15.2.rel1; GCC-Runtime.txt)
- crt-pi CRT shader (Copyright (C) 2015-2016 davej, via BMC64 / BMA800XL):
  GNU GPL v2.0 or later (crt-pi.txt, GPL-2.0.txt)
- Linux V3D / BCM2835 power driver references (Broadcom / Raspberry Pi,
  rpi-6.18.y):
  GNU GPL v2.0 or later (Linux-V3D.txt, GPL-2.0.txt)
- Mesa V3D driver references (Broadcom / Raspberry Pi Ltd / Intel / Rob Clark /
  Collabora):
  MIT License (Mesa-MIT.txt)
- Raspberry Pi 5 device trees (bcm2712-rpi-5-b.dtb, bcm2712d0-rpi-5-b.dtb,
  bcm2712-rpi-500.dtb) and overlays (overlays/bcm2712d0.dtbo):
  See /COPYING.linux
- Raspberry Pi Wi-Fi firmware (bundled via BM800Pad / BMC64 from
  RPi-Distro/firmware-nonfree):
  See /firmware/LICENCE.broadcom_bcm43xx, /firmware/LICENCE.cypress, and
  /firmware/LICENCE.synaptics

Emulator Cores
--------------
- BM7800 — ProSystem Atari 7800 emulator core (Copyright 2003-2005 Greg Stanton
  and libretro contributors; modified 2026 for BM7800):
  GNU GPL v2.0 or later (ProSystem.txt, GPL-2.0.txt)
  Includes PokeySound & TiaSound (Copyright (C) 1997 Ron Fries, LGPL-2.0),
  libretro boolean.h (Copyright (C) 2010-2015 The RetroArch team, MIT), and
  BupBoop / CoreTone audio engine (Copyright (C) 2015-2016 Osman Celimli,
  zlib License; BupBoop.txt)
- BM800Pad — Atari 800XL / XE / 5200 emulator
  (hall9003-arch/BM800Pad, based on BMA800XL by aminch, BMC64 by Randy Rossi,
  atari800 by David Firth & the Atari800 Development Team [GPL-2.0+], AltirraOS
  & Altirra BASIC by Avery Lee, Mbed TLS, zlib, and libpng):
  GNU GPL v3.0 or later / GPL v2.0+ (see README-BM800Pad.txt and individual
  notices in this directory)
- BMC64 — Commodore 64 emulator
  (Randy Rossi / VICE Team; built from randyrossi/bmc64 v5.7.0 with
  RPIMultiEmu's Pi 5 BCM2712 DWC2 USB-C OTG host patches):
  GNU GPL v3.0 or later / GPL v2.0+ / Apache 2.0 (see BMC64-VICE.txt and
  README-BMC64.txt if present)
- BMColeco — Gearcoleco ColecoVision emulator core (Copyright (C) 2021 Ignacio
  Sanchez):
  GNU GPL v3.0 or later (Gearcoleco.txt)
  Includes Blip_Buffer / Sms_Snd_Emu (Copyright (C) 2003-2007 Shay Green,
  LGPL v2.1+; Blip_Buffer.txt) and miniz (Rich Geldreich / RAD Game Tools /
  Valve Software, MIT; miniz.txt)
- BM2600Pad — Stella Atari 2600 VCS emulator core (stella2014-libretro by
  Bradford W. Mott, Stephen Anthony, and the Stella Team; modified 2026 for
  BM2600Pad direct paddle resistance):
  GNU GPL v2.0 or later (Stella.txt, GPL-2.0.txt)
  Includes Thumbulator ARM7TDMI interpreter (David Welch / Stella Team),
  Array.hxx derived from ScummVM (Copyright (C) 2002-2004 The ScummVM project,
  GPL-2.0+), MD5 derived from the RSA Data Security, Inc. MD5 Message-Digest
  Algorithm (Copyright (C) 1991-2 RSA Data Security, Inc.), and miniz (MIT;
  miniz.txt)
- FBNeoFullPad — FinalBurn Neo full-romset emulator core (libretro/FBNeo by
  Team FB Neo, incorporating Final Burn by Dave, MAME CPU/sound cores & drivers
  by MAMEdev / Nicola Salmoria, libspng, LZMA SDK, zlib, dr_libs, and
  RetroArch libretro.h [MIT]):
  Non-commercial FBNeo / MAME license (see FBNeo.txt).
  IMPORTANT: Because FBNeo's license includes non-commercial and no-donation
  restrictions that conflict with GNU GPL v3.0 binary redistribution,
  fbneofullpad-rpi5.img is intended for personal, non-commercial self-builds
  from source and must not be sold, monetized, or used to solicit donations.

Corresponding Source Code
-------------------------
Complete corresponding source code for RPIMultiEmu (including Circle, BMC64,
Stella, ProSystem, and FBNeo patches and all build scripts) is available at:
  https://github.com/hall9003-arch/RPIMultiEmu (branch: main)

Full third-party software documentation:
  https://github.com/hall9003-arch/RPIMultiEmu/blob/main/docs/THIRD_PARTY.md

Upstream sources:
  - BM800Pad:       https://github.com/hall9003-arch/BM800Pad
  - BM2600Pad:      https://github.com/hall9003-arch/BM2600Pad
  - BMA800XL:       https://github.com/aminch/bma800xl
  - BMC64:          https://github.com/randyrossi/bmc64
  - ProSystem:      https://github.com/libretro/prosystem-libretro
  - Gearcoleco:     https://github.com/drhelius/Gearcoleco
  - Stella:         https://github.com/stella-emu/stella (stella2014-libretro: https://github.com/libretro/stella2014-libretro)
  - FBNeo:          https://github.com/libretro/FBNeo
  - circle-stdlib:  https://github.com/smuehlst/circle-stdlib
  - Circle:         https://github.com/rsta2/circle
