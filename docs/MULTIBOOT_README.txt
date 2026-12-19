RPIMultiEmu — Bare-Metal Multi-Boot SD Card (Pi 5)
==================================================
Atari 7800 (BM7800) + Atari 800XL (BM800Pad) + Commodore 64 (BMC64) + ColecoVision (BMColeco) + Atari 2600 (BM2600Pad) + FinalBurn Neo Arcade (BMFBNeo) + MAME 2003 Arcade (BMMAME2003)

Quick Start
-----------
1. Copy ALL files and folders from this directory to the root of a
   FAT32-formatted microSD card.
2. Add your BIOS and game files into each system's subdirectory (see below).
3. Insert the SD card into a Raspberry Pi 5 (5 / 500 / 500+) and power on.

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

- FinalBurn Neo Arcade (BMFBNeo / libretro FBNeo Arcade):
    /fbneo/roms/           Arcade ROM sets: .zip .7z (FBNeo set)
    /fbneo/bios/           Shared BIOS archives (neogeo.zip, pgm.zip, qsound.zip...)
    /fbneo/states/         Save states (.s0 - .s9)
    /fbneo/saves/          Arcade NVRAM, EEPROM, and high scores

- MAME 2003 Arcade (BMMAME2003 / libretro MAME 0.78):
    /mame2003/roms/        Arcade ROM sets: .zip (MAME 0.78 reference set)
    /mame2003/bios/        Shared BIOS archives (neogeo.zip, pgm.zip, stvbios.zip...)
                           Optional: /mame2003/bios/mame2003/{samples,artwork,hiscore.dat}
    /mame2003/states/      Save states (.s0 - .s9)
    /mame2003/saves/       Arcade NVRAM, configs, and high scores

Boot Menu Controls
------------------
- Up / Down (or D-Pad / Left Stick / GPIO Port 1):  Select system or option
- Enter / Space / Gamepad A or B / GPIO Fire:       Boot selected system
- Number keys 1 / 2 / 3 / 4 / 5 / 6 / 7:            Quick-launch system 1-7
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
- GPIO Joysticks & 4 Paddles (BM800Pad Dual DE-9 + RP2040-Zero UART3 GPIO 9):
                   Auto-detected per port by default (joy1_mode=auto joy2_mode=auto).
                   Supports 2 Atari CX40 joysticks, 1 joystick + 2 paddles, or all
                   4 Atari CX30 paddles; includes Live Controller & Paddle Test in OSD
                   (Controllers & Paddles -> Controller & Paddle Test).
- USB Mouse:       Horizontal movement + Left Click -> Paddle 0 (when Port 1 GPIO
                   paddles are not active)
- Quick Save/Load: F7 / F8 | Gamepad Select+R / Select+L

FinalBurn Neo Arcade (BMFBNeo) Controls
---------------------------------------
- OSD Menu:        F1 / Esc (Keyboard) | Home or Select+Start (Gamepad)
- Player 1:        Arrows, Z/Space/LCtrl (Btn 1), X/LAlt (Btn 2),
                   A/LShift (Btn 3), S (Btn 4), Q (Btn 5), W (Btn 6)
                   5/RShift (Coin), 1/Enter (Start), 6/2 (P2 Coin/Start)
                   Gamepad (P1-P4): D-Pad, A/B/X/Y/L/R (6-Button Arcade),
                                    Select (Coin), Start (Start)
- Service / Test:  F2 (Keyboard) or Hold Start (when enabled in Arcade Options)
- Quick Save/Load: F7 / F8 | Gamepad Select+R / Select+L | F3 (Reset)
- Trackball/Gun:   USB Mouse movement + Left/Right Click

MAME 2003 Arcade (BMMAME2003) Controls
--------------------------------------
- OSD Menu:        F1 / Esc (Keyboard) | Home or Select+Start (Gamepad)
- MAME Menu/DIPs:  Tab (Keyboard) or Arcade Options -> MAME Menu (DIPs)
- Player 1:        Arrows, Z/Space/LCtrl (Btn 1), X/LAlt (Btn 2),
                   A/LShift (Btn 3), S (Btn 4), Q (Btn 5), W (Btn 6)
                   5/RShift (Coin), 1/Enter (Start), 6/2 (P2 Coin/Start)
                   Gamepad (P1-P4): D-Pad, A/B/X/Y/L/R (6-Button Arcade),
                                    Select (Coin), Start (Start)
- Service / Test:  F2 (Keyboard) / 9 (Service)
- Quick Save/Load: F7 / F8 | Gamepad Select+R / Select+L | F3 (Reset)
- Trackball/Dial:  USB Mouse movement + Left/Right Click

How Multi-Boot Works
--------------------
Normal power-on boots bootmenu-rpi5.img on Raspberry Pi 5.
Selecting a system writes a one-shot SD:/tryboot.txt and triggers Raspberry Pi
hardware tryboot (mailbox tag 0x00038064) for a clean bare-metal reset into:
  - bm7800-rpi5.img     (cmdline-bm7800.txt)
  - bm800pad-rpi5.img   (cmdline-bm800pad.txt)
  - bmc64-rpi5.img      (cmdline-bmc64.txt)
  - bmcoleco-rpi5.img   (cmdline-bmcoleco.txt)
  - bm2600pad-rpi5.img  (cmdline-bm2600pad.txt)
  - bmfbneo-rpi5.img    (cmdline-bmfbneo.txt)
  - bmmame2003-rpi5.img (cmdline-bmmame2003.txt)
Because tryboot is one-shot in Pi 5 firmware, any subsequent reboot or power
cycle automatically returns to the Boot Menu.
