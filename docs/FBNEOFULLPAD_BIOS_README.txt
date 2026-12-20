FinalBurn Neo Full Romset + GPIO/4-Paddles (FBNeoFullPad) BIOS & Folder Guide
=============================================================================

FBNeoFullPad is compiled with the complete FinalBurn Neo driver set
(Makefile.all): all Arcade boards PLUS all FBNeo home consoles & computers,
with native Raspberry Pi 5 GPIO Dual DE-9 joysticks, RP2040-Zero UART3
4-player paddles, hot-plug auto-detection, and per-game configuration files.

BIOS Archives (place inside /fbneofullpad/bios/):
  Arcade BIOS:
    - neogeo.zip       SNK Neo Geo MVS / AES / UniBIOS
    - pgm.zip          IGS PolyGame Master BIOS
    - qsound.zip       Capcom QSound DSP ROM (if not merged)
    - skns.zip         Super Kaneko Nova System BIOS
    - decocass.zip     Data East Cassette System BIOS
    - isgsm.zip        IGS027A / ISGSM BIOS
    - midssio.zip      Midway SSIO sound ROMs
    - ym2608.zip       Yamaha YM2608 internal rhythm ROM
  Console / CD / Computer BIOS:
    - neocdz.zip       Neo Geo CD BIOS (for /fbneofullpad/roms/neocd/ .chd/.cue)
    - pce_scdsys.zip   PC Engine Super CD-ROM2 System Card (for pcecd/)
    - segacd.zip       Sega CD BIOS (for segacd/)
    - fdsbios.zip      Famicom Disk System BIOS (for fds/)
    - coleco.zip       ColecoVision BIOS (for coleco/)
    - msx.zip          MSX1 BIOS (for msx/)
    - channelf.zip     Fairchild Channel F BIOS (for channelf/)
    - spec128.zip      ZX Spectrum BIOS (for spectrum/)
    - gbabios.zip      Game Boy Advance BIOS (for gba/)

Optional Extras:
  - Place hiscore.dat inside /fbneofullpad/bios/fbneo/ for arcade high-score saving.
  - Place arcade audio samples inside /fbneofullpad/bios/fbneo/samples/.

ROM Organization (/fbneofullpad/roms/):
  - Arcade ROM sets (.zip / .7z) go directly in /fbneofullpad/roms/.
  - Home console & computer ROM sets (.zip / .7z) and CD images
    (.chd / .cue / .ccd / .m3u) are automatically recognized by either:
      1. Prefixing the zip name (e.g. md_sonic.zip, nes_smb.zip, snes_smw.zip), OR
      2. Placing them in a matching subfolder under /fbneofullpad/roms/:
         megadrive/  s32x/      segacd/    sms/       gamegear/  sg1000/
         nes/        fds/       snes/      gba/       pce/       tg16/
         sgx/        pcecd/     neocd/     ngp/       coleco/    msx/
         spectrum/   channelf/  astrocade/ atari2600/

Per-Game Configs (/fbneofullpad/configs/):
  - Save game-specific settings from the OSD (Main Menu -> Save Game Settings),
    or create /fbneofullpad/configs/<romname>.cfg manually.
  - Ships with warlords.cfg pre-configured to paddle_range=wide (Wide 1.35x).
  - Games without a file here automatically inherit global defaults from
    SD:/fbneofullpad.cfg (and cmdline-fbneofullpad.txt).
