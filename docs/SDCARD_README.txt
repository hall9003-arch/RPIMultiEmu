RPIMultiEmu — Bare-Metal Multi-Boot SD Card (Pi 4)
==================================================
Atari 7800 (BM7800) + Atari 800XL (BM800Pad) + Commodore 64 (BMC64) + ColecoVision (BMColeco) + Atari 2600 (BM2600Pad) + FinalBurn Neo Full + Paddles (FBNeoFullPad)

Quick Start
-----------
1. Copy ALL files and folders from this directory to the root of a
   FAT32-formatted microSD card.
2. Add your BIOS and game files into each system's subdirectory (see below).
3. Insert the SD card into a Raspberry Pi 4 B or Pi 400 (including the
   GeeekPi DeskPi Lite DP-0009 case) and power on.

GeeekPi DeskPi Lite Front USB 2.0 Ports
---------------------------------------
config.txt and tryboot.txt enable otg_mode=1 by default so the 2 front USB 2.0
ports on the GeeekPi DeskPi Lite (DP-0009) case work alongside the 4 rear USB-A
ports (6 ports total, hot-pluggable) in the Boot Menu and all 6 emulators
(BM7800, BM800Pad, BMC64, BMColeco, BM2600Pad, and FBNeoFullPad). (Safe on a
bare Pi 4; comment out otg_mode=1 in config.txt to disable.)

Per-System Subdirectory Layout
------------------------------
- Atari 7800 (BM7800):
    /atari7800/roms/       Cartridges: .a78 .bin .cdf
    /atari7800/bios/       Optional: 7800 BIOS (U).rom / 7800 BIOS (E).rom
    /atari7800/states/     Save states (.s0 - .s9)

- Atari 800XL / 130XE / 5200 (BM800Pad, gpio_joysticks=1 joy1_mode=auto joy2_mode=auto root=/atari800):
    /atari800/ROM/         Optional: real Atari OS/BASIC/5200 ROMs (AltirraOS built-in)
    /atari800/disks/       Disk images (.atr .xfd .dcm)
    /atari800/programs/    Executables (.xex .com .exe)
    /atari800/carts/       Cartridges (.car .rom .bin)
    /atari800/tapes/       Cassette images (.cas)
    /atari800/states/      Save states

- Commodore 64 (BMC64, configured via settings.txt dir_convention=1):
    /C64/bios/             REQUIRED: kernal (8K), basic (8K), chargen (4K)
                           RECOMMENDED: d1541II (16K, for 1541-II disk drive)
                           (VICE 3.x names like kernal-901227-03.bin are
                            auto-synced by the Boot Menu into /C64/!)
    /C64/disks/            Disk images (.d64 .g64 .d71 .d81) & .prg
    /C64/carts/            Cartridges (.crt .bin)
    /C64/tapes/            Tape images (.tap .t64)
    /C64/prg/              Program files (.prg .p00)
    /C64/snapshots/        Snapshots

- ColecoVision (BMColeco / Gearcoleco):
    /coleco/bios/          REQUIRED: 8 KB coleco.rom BIOS dump
    /coleco/roms/          Cartridges: .col .cv .rom .bin .zip
    /coleco/states/        Save states (.s0 - .s9)

- Atari 2600 VCS (BM2600Pad / Stella, gpio_joysticks=1 joy1_mode=auto joy2_mode=auto):
    /atari2600/roms/       Cartridges: .a26 .bin .rom .zip (no BIOS required)
    /atari2600/states/     Save states (.s0 - .s9)
    SD:/bm2600pad.cfg      Saved settings (OSD -> Save Settings)

- FinalBurn Neo Full + Paddles (FBNeoFullPad / libretro FBNeo Full,
  gpio_joysticks=1 joy1_mode=auto joy2_mode=auto):
    /fbneofullpad/roms/    Full FBNeo romset: .zip .7z .chd .cue .ccd .m3u
                           (Arcade + console subfolders: megadrive, s32x, segacd,
                            sms, gamegear, sg1000, nes, fds, snes, gba, pce, tg16,
                            sgx, pcecd, neocd, ngp, coleco, msx, spectrum, channelf,
                            astrocade, atari2600 — or prefixed zips like md_*.zip)
    /fbneofullpad/bios/    Shared arcade & console BIOS archives (neogeo.zip, pgm.zip,
                           neocdz.zip, pce_scdsys.zip, segacd.zip, fdsbios.zip...)
    /fbneofullpad/states/  Save states (.s0 - .s9)
    /fbneofullpad/saves/   NVRAM, EEPROM, SRAM, and high scores
    /fbneofullpad/configs/ Per-game config overrides (<romname>.cfg, pre-seeded with
                           warlords.cfg for Wide 1.35x paddle sweep)
    SD:/fbneofullpad.cfg   Global saved settings (OSD -> Save Global Settings)

Boot Menu Controls
------------------
- Up / Down (or D-Pad / Left Stick / GPIO Port 1):  Select system or option
- Enter / Space / Gamepad A or B / GPIO Fire:       Boot selected system
- Number keys 1 / 2 / 3 / 4 / 5 / 6:                Quick-launch system 1-6
- Left / Right on "Auto-Boot Last System":          Off, 3s, 5s, or 10s
- Returning to Boot Menu:                           Select "Reboot" in any emulator
                                                    (or power-cycle the Pi)

ColecoVision (BMColeco) Controls
--------------------------------
- OSD Menu:        F1 / Esc (Keyboard) | Home or Select+Start (Gamepad)
- Virtual Keypad:  F2 (Keyboard) | Select+Y (Gamepad) | Main Menu -> Virtual Keypad
- Player 1:        Arrows, Z/Ctrl/Space (Left Fire), X/Alt (Right Fire),
                   Top-row 0-9, - (*), = (#) or Numpad 0-9, *, / (#)
                   Gamepad: D-Pad/Stick, A/Btn0 (Left Fire), B/Btn1 (Right Fire),
                            X (Keypad 1), Y (Keypad 2), L (*), R (#), Start (1)
- Roller / Turbo:  USB Mouse horizontal movement -> Spinner 1
- Quick Save/Load: F7 / F8 | Gamepad Select+R / Select+L

Atari 2600 (BM2600Pad / Stella) Controls
----------------------------------------
- OSD Menu:        F1 / Esc (Keyboard) | Home or Select+Start (Gamepad)
- Player 1:        Arrows, Z/Ctrl/Space (Fire), X/Alt (Genesis/Booster Fire 2)
                   Gamepad: D-Pad/Stick, A/Btn0 (Fire), B/Btn1 (Fire 2 / Fire),
                            Start (Console Reset), Select (Game Select)
- Console Switches: F2 (Reset), F3 (Select), F4 (Color/B&W),
                    F5 (Left Diff A/B), F6 (Right Diff A/B)
- GPIO Joysticks & 4 Paddles (BM800Pad Dual DE-9 + RP2040-Zero UART4 GPIO 9):
                   Auto-detected per port by default (joy1_mode=auto joy2_mode=auto).
                   Supports 2 Atari CX40 joysticks, 1 joystick + 2 paddles, or all
                   4 Atari CX30 paddles; includes Live Controller & Paddle Test in OSD
                   (Controllers & Paddles -> Controller & Paddle Test).
- USB Mouse:       Horizontal movement + Left Click -> Paddle 0 (when Port 1 GPIO
                   paddles are not active)
- Quick Save/Load: F7 / F8 | Gamepad Select+R / Select+L

FinalBurn Neo Full + Paddles (FBNeoFullPad) Controls
----------------------------------------------------
- OSD Menu:        F1 / Esc (Keyboard) | Home or Select+Start (Gamepad)
- Player 1:        Arrows, Z/Space/LCtrl (Btn 1), X/LAlt (Btn 2),
                   A/LShift (Btn 3), S (Btn 4), Q (Btn 5), W (Btn 6)
                   5/6/7/8 or RShift (Coin P1-P4), 1/2/3/4 or Enter (Start P1-P4)
                   Gamepad (P1-P4): D-Pad + Dual Analog, A/B/X/Y/L/R/L2/R2/L3/R3,
                                    Select (Coin/Select), Start (Start)
- GPIO Joysticks & 4 Paddles (BM800Pad Dual DE-9 + RP2040-Zero UART4 GPIO 9):
                   Auto-detected per port by default (joy1_mode=auto joy2_mode=auto).
                   Supports 2 DE-9 joysticks (1- or 2-button), 1 joystick + 2 paddles,
                   or all 4 Atari CX30 paddles (P1-P4) with dynamic Mouse (ball only)
                   / Classic switching and Live Controller & 4-Paddle Test in OSD.
- Per-Game Config: Main Menu -> Save Game Settings / Reset Game Settings writes or
                   removes /fbneofullpad/configs/<romname>.cfg.
- Service / Test:  F2 (Keyboard) or Hold Start (when enabled in Core Options)
- Quick Save/Load: F7 / F8 | Gamepad Select+R / Select+L | F3 (Reset)
- Trackball/Gun:   USB Mouse movement + Left/Right Click (P1 fallback when GPIO Paddle 0 absent)

How Multi-Boot Works
--------------------
Normal power-on boots bootmenu-rpi4.img (with armstub8-rpi4.bin) on Raspberry Pi 4.
Selecting a system writes a one-shot SD:/tryboot.txt and triggers Raspberry Pi
hardware tryboot (mailbox tag 0x00038064) for a clean bare-metal reset into:
  - bm7800-rpi4.img       (cmdline-bm7800.txt)
  - bm800pad-rpi4.img     (cmdline-bm800pad.txt)
  - bmc64-rpi4.img        (cmdline-bmc64.txt)
  - bmcoleco-rpi4.img     (cmdline-bmcoleco.txt)
  - bm2600pad-rpi4.img    (cmdline-bm2600pad.txt)
  - fbneofullpad-rpi4.img (cmdline-fbneofullpad.txt)
Because tryboot is one-shot in Pi 4 firmware, any subsequent reboot or power
cycle automatically returns to the Boot Menu.

Licensing & Corresponding Source Code
-------------------------------------
RPIMultiEmu's host layer, Boot Menu, and emulator ports are licensed under the
GNU GPL v3.0 or later (see /LICENSE.txt). Full third-party credits, notices,
and license texts (including BMA800XL, BMC64/VICE, ProSystem, BupBoop,
Gearcoleco, Blip_Buffer, Stella, miniz, FBNeo, Circle/circle-stdlib, FatFs,
crt-pi, Linux V3D, Mesa, newlib/libgloss, and GCC Runtime) are in /licenses/
(start with /licenses/README.txt). Raspberry Pi 4 firmware and device tree
licenses are in /LICENCE.broadcom, /COPYING.linux, and /firmware/.

Note: FBNeoFullPad incorporates FinalBurn Neo under its non-commercial /
no-donation license (/licenses/FBNeo.txt); fbneofullpad-rpi4.img is intended
for personal, non-commercial self-builds from source and must not be sold or
monetized.

Complete corresponding source code (including all patches and build scripts):
  https://github.com/hall9003-arch/RPIMultiEmu (branch: rpi4)
  BM800Pad:  https://github.com/hall9003-arch/BM800Pad
  BM2600Pad: https://github.com/hall9003-arch/BM2600Pad
  BMC64:     https://github.com/randyrossi/bmc64
  BMA800XL:  https://github.com/aminch/bma800xl
