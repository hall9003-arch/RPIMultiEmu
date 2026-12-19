FinalBurn Neo Full Romset (BMFBNeoFull) BIOS & Folder Guide
===========================================================

BMFBNeoFull is compiled with the complete FinalBurn Neo driver set
(Makefile.all): all Arcade boards PLUS all FBNeo home consoles & computers.

BIOS Archives (place inside /fbneofull/bios/):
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
    - neocdz.zip       Neo Geo CD BIOS (for /fbneofull/roms/neocd/ .chd/.cue)
    - pce_scdsys.zip   PC Engine Super CD-ROM2 System Card (for pcecd/)
    - segacd.zip       Sega CD BIOS (for segacd/)
    - fdsbios.zip      Famicom Disk System BIOS (for fds/)
    - coleco.zip       ColecoVision BIOS (for coleco/)
    - msx.zip          MSX1 BIOS (for msx/)
    - channelf.zip     Fairchild Channel F BIOS (for channelf/)
    - spec128.zip      ZX Spectrum BIOS (for spectrum/)
    - gbabios.zip      Game Boy Advance BIOS (for gba/)

Optional Extras:
  - Place hiscore.dat inside /fbneofull/bios/fbneo/ for arcade high-score saving.
  - Place arcade audio samples inside /fbneofull/bios/fbneo/samples/.

ROM Organization (/fbneofull/roms/):
  - Arcade ROM sets (.zip / .7z) go directly in /fbneofull/roms/.
  - Home console & computer ROM sets (.zip / .7z) and CD images
    (.chd / .cue / .ccd / .m3u) are automatically recognized by either:
      1. Prefixing the zip name (e.g. md_sonic.zip, nes_smb.zip, snes_smw.zip), OR
      2. Placing them in a matching subfolder under /fbneofull/roms/:
         megadrive/  s32x/      segacd/    sms/       gamegear/  sg1000/
         nes/        fds/       snes/      gba/       pce/       tg16/
         sgx/        pcecd/     neocd/     ngp/       coleco/    msx/
         spectrum/   channelf/  astrocade/ atari2600/
