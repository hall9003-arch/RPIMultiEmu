# Raspberry Pi 5, Pi 500 and Pi 500+ (USB-C OTG Host Support)

RPIMultiEmu runs on the Raspberry Pi 5, Pi 500, and Pi 500+ as 64-bit bare-metal kernels (`bootmenu-rpi5.img` booting into `bm7800-rpi5.img`, `bm800pad-rpi5.img`, `bmc64-rpi5.img`, `bmcoleco-rpi5.img`, `bm2600pad-rpi5.img`, and `fbneofullpad-rpi5.img`). The Pi 5 bootloader resides in its EEPROM, so the SD card only needs the BCM2712 device trees and `overlays/bcm2712d0.dtbo`.

## USB-C OTG Host Mode (BCM2712 DWC2 alongside RP1 xHCI)

On Raspberry Pi 5, the 4 rear USB-A ports are handled by the **RP1** southbridge's dual xHCI controllers (`CUSBSubSystem`), while the **USB-C port** is wired to BCM2712's internal **Synopsys DesignWare DWC2 USB 2.0 OTG controller** (`0x1000480000`, `GIC_SPI(73)`, firmware power domain 6).

RPIMultiEmu includes `src/patches/circle_pi5_usb_otg_patch.diff` to run Circle's `CDWHCIDevice` simultaneously alongside RP1's dual xHCI controllers — with 64-bit MMIO registers, forced host mode, direct 1:1 AXI DMA addressing, and an automatic 32-bit `HEAP_LOW` DMA bounce buffer for 8 GB / 16 GB boards.

`config.txt` and `tryboot.txt` enable `otg_mode=1` by default (Linux-style `dtoverlay=dwc2,dr_mode=host` is also recognized automatically when `usb_otg=auto`):

```ini
otg_mode=1
```

With the default `usb_otg=auto`:
- **All 4 RP1 USB-A ports + the USB-C OTG port** operate simultaneously with hot-plug support in the **Boot Menu** and **all 6 emulators** (**`BM7800`**, **`BM800Pad`**, **`BMC64`** built from source with `src/patches/bmc64_pi5_usb_otg_patch.diff`, **`BMColeco`**, **`BM2600Pad`**, and **`FBNeoFullPad`**) — for USB-C OTG hubs, adapters, or cases/carrier boards routing front USB through USB-C when powered via GPIO 5V, PoE+, or a PD splitter hub.
- Leaving `otg_mode=1` enabled is safe when powering the Pi 5 from a normal USB-C power supply (if no USB data device is attached on USB-C, initialization completes quickly and the 4 RP1 USB-A ports work normally).
- To disable the BCM2712 USB-C OTG controller, comment out `otg_mode=1` in `config.txt` or add `usb_otg=0` to `cmdline*.txt` / `*.cfg`.

## Display & Resolution

RPIMultiEmu drives the BCM2712 HVS and HDMI PHY directly (`src/kms/pi5/`) to lock the display refresh rate to authentic console timing (e.g., **59.92 Hz NTSC** / **49.86 Hz PAL** for Atari 7800).

Because the Pi 5 firmware ignores `hdmi_mode` in `config.txt`, choose your resolution from the OSD menu (*Video & CRT Settings → Pi 5 Resolution*) or the emulator's `cmdline-*.txt`:
- `resolution=auto` (firmware preferred mode)
- `resolution=1920x1080` (recommended for `crt_shader=1` and curvature)
- `resolution=1280x720` (fills more of the screen with integer-scaled sharp pixels)

## V3D 7.1 GPU CRT Shaders & Fan Control

- RPIMultiEmu drives the Pi 5's **V3D 7.1** GPU directly (`src/v3d/shader71_*.h`) for hardware-accelerated `crt-pi` scanlines, smooth scaling, and curvature, with automatic ARM fallback (`crt_gpu=0`).
- Active Pi 5 fan control and power-button polling are handled automatically on core 0 (`src/pi45/`).

## Audio & Shut Down

- Audio outputs over HDMI on the active port (HDMI0 if both are connected). The Pi 5 / 500 have no 3.5 mm headphone jack.
- *Shut Down Pi* (OSD menu, keyboard power key, or a short press of the Pi 5 power button) halts the board cleanly; pressing the power button wakes it again.

## GPIO Joysticks & RP2040-Zero 4-Paddle Bridge (UART3)

- On Raspberry Pi 5, **BM800Pad** (Atari 800XL/XE/5200), **BM2600Pad** (Atari 2600 VCS), and **FBNeoFullPad** (FinalBurn Neo Full) support native Dual DE-9 GPIO joysticks and up to 4 Atari CX30 paddles via the Waveshare RP2040-Zero ADC bridge connected to **UART3 (`GPIO 9 / RXD3`, Pin 21)** at `921,600` baud, leaving UART0 (`GPIO 14/15`) free for debug logs. See [PADDLE_INTEGRATION.md](PADDLE_INTEGRATION.md).
