# Technical Specification: GPIO Paddles & Joysticks on Raspberry Pi 5 (`BM2600Pad` & `FBNeoFullPad`)

## 1. System Architecture Overview

- **Target Platform:** Raspberry Pi 5 / Pi 500 / Pi 500+ running **RPIMultiEmu**'s bare-metal **BM2600Pad** (**Circle** C++ framework + **Stella** Atari 2600 core).
- **Hardware Compatibility:** 100% pin-compatible and firmware-compatible with **BM800Pad** (`Dual DE-9 Breadboard`, `Dual DE-9 Pi 5 HAT PCB`, and `Waveshare RP2040-Zero` running `bma800xl_rp2040_zero_paddles.uf2`).
- **Dual-Path Low-Latency Input:**
  - **Digital Atari Joysticks & Paddle Fire Buttons (Ports 1 & 2):** Wired directly to the Raspberry Pi 5 40-pin GPIO header with internal pull-ups (`GPIOModeInputPullUp`) — ~0 µs latency; joysticks work standalone even if the RP2040-Zero is disconnected.
  - **4-Channel Analog Atari CX30 Paddles (`INPT0–INPT3`):** Sampled at 1000 Hz by the Waveshare RP2040-Zero's 4 exposed 12-bit ADCs (`GP26–GP29`), linearized across the `220 kΩ` divider network to `0–228` (or `0xFF` when unplugged), and streamed over **RP2040 UART0 (`GP0`) → Raspberry Pi 5 UART3 (`GPIO 9 / RXD3`, Pin 21) at 921,600 baud** (`~65 µs` packet transfer), leaving **RPi 5 UART0 (`GPIO 14/15`)** free for 115,200 baud console logging.

---

## 2. RP2040-Zero Serial Protocol (Shared with BM800Pad)

- **Transport:** `921,600` baud, 8N1, 1000 Hz frame rate.
- **6-Byte Binary Packet:** `[0xAA, 0x55, POT0, POT1, POT2, POT3]`
  - `0xAA, 0x55`: 2-byte sync header validated by `CKernel::FeedGPIOPaddleBytes()` on Core 0.
  - `POT0` (`GP26/ADC0`): Port 1 (`J1`) DE-9 Pin 9 → Atari 2600 **Paddle 0 / 1A (`INPT0`)**.
  - `POT1` (`GP27/ADC1`): Port 1 (`J1`) DE-9 Pin 5 → Atari 2600 **Paddle 1 / 1B (`INPT1`)**.
  - `POT2` (`GP28/ADC2`): Port 2 (`J2`) DE-9 Pin 9 → Atari 2600 **Paddle 2 / 2A (`INPT2`)**.
  - `POT3` (`GP29/ADC3`): Port 2 (`J2`) DE-9 Pin 5 → Atari 2600 **Paddle 3 / 2B (`INPT3`)**.
  - **Value Encoding:**
    - `0` = Full CW / right (`R_pot ≈ 0 Ω`).
    - `228` = Full CCW / left (`R_pot ≈ 850 kΩ–1 MΩ`).
    - `0xFF` = Channel absent (no paddle plugged in; `R2–R5` pull ADC near `0 V`).
- **Core 0 → Core 1 Transfer (`src/kernel.cpp`):**
  - Core 0 drains UART3 non-blockingly in `CKernel::PollGPIOPaddles()`, clamps non-`0xFF` bytes to `0..228`, and publishes a 64-bit atomic snapshot (`bit 32 = valid`, bytes `0..3 = POT0..POT3`).
  - If no valid frame arrives for **500 ms**, Core 0 clears the valid bit so `Auto` mode falls back cleanly to Joystick.
  - Core 1 reads `host_gpio_paddle(port, paddle)` lock-free (`0..228` or `-1` when absent/disabled).

---

## 3. Atari 2600 Hardware & Stella Core Integration

### A. Analog Potentiometer Resistance (`INPT0–INPT3`)

On real Atari 2600 hardware, TIA measures how long each paddle's 1 MΩ potentiometer takes to charge an internal capacitor after `VBLANK` D7 is cleared (`TIA::dumpedInputPort()` in `third_party/stella/src/emucore/TIA.cxx`).

`bm2600_pot_to_ohms()` in `src/a2600/input.cpp` converts the RP2040 `POT` byte (`0..228`) linearly to Ohms:

```text
resistance_ohms = (pot * max_ohm + 114) / 228
```

| `paddle_range` | `max_ohm` | NTSC Charge Span | Behavior |
| :--- | :--- | :--- | :--- |
| `authentic` *(default)* | `1,000,000 Ω` | `0..251` scanlines | Matches real 1.0 MΩ Atari CX30 paddles on a 2600 |
| `wide` | `1,400,000 Ω` | `0..352` scanlines | Matches Stella's Stelladaptor/2600-daptor full range |
| `tight` | `850,000 Ω` | `0..214` scanlines | Tighter sensitivity / wider knob rotation across screen |

Rather than routing through Stella's delta-gated `SALeftAxis*` Stelladaptor path (which skips updates when `abs(delta) <= 10` and can be hijacked by mouse/digital state on Frame 1 or after loading a save state), BM2600Pad adds `Paddles::setDirectResistance(resP0, resP1, enabled)` to `third_party/stella/src/emucore/Paddles.cxx`:

- Updates `myAnalogPinValue[Controller::Nine]` and `myAnalogPinValue[Controller::Five]` deterministically every frame.
- Respects Stella's `Controller_SwapPaddles` (`swappaddle`) property automatically.
- Maps individual unplugged channels (`pot < 0`) to `Controller::maximumResistance` (open circuit).
- Keeps `SALeftAxis*` / `SARightAxis*` at `0` so `Joystick::update()` never sees phantom deflections.

### B. Atari 2600 Paddle Fire Buttons (`SWCHA`)

Matching BM800Pad's Dual DE-9 wiring and real Atari CX30 paddle pairs:

| Paddle | Potentiometer Pin | Fire Button DE-9 Pin | RPi 5 GPIO (Physical Pin) | Stella Event (`SWCHA` Bit) |
| :--- | :--- | :--- | :--- | :--- |
| **Paddle 0 (1A)** | `J1` Pin 9 (`POT0`) | **`J1` Pin 3 (Left)** | `GPIO 27` (Pin 13) | `Event::PaddleZeroFire` (D7 / `0x80`) |
| **Paddle 1 (1B)** | `J1` Pin 5 (`POT1`) | **`J1` Pin 4 (Right)** | `GPIO 22` (Pin 15) | `Event::PaddleOneFire` (D6 / `0x40`) |
| **Paddle 2 (2A)** | `J2` Pin 9 (`POT2`) | **`J2` Pin 3 (Left)** | `GPIO 12` (Pin 32) | `Event::PaddleTwoFire` (D3 / `0x08`) |
| **Paddle 3 (2B)** | `J2` Pin 5 (`POT3`) | **`J2` Pin 4 (Right)** | `GPIO 13` (Pin 33) | `Event::PaddleThreeFire` (D2 / `0x04`) |

When a GPIO port is active in Paddles mode, `src/a2600/input.cpp` suppresses GPIO joystick merging and digital paddle slewing on that jack so pressing Paddle A/B fire never deflects a direction or slews a paddle.

### C. Per-Port Auto-Detection (`joy1_mode=auto`, `joy2_mode=auto`)

Mirrors `BM800Pad/src/port/gamepad.c` (`update_gpio_auto()`):

1. `present = (host_gpio_paddle(port, 0) >= 0 || host_gpio_paddle(port, 1) >= 0)`.
2. `joy_only = (host_gpio_joystick(port) & (HOST_JOY_UP | HOST_JOY_DOWN | HOST_JOY_FIRE)) != 0`.
3. Hardware attach (`!prev_present && present`) clears override → **Paddles**.
4. Hardware detach (`!present`) clears override → **Joystick**.
5. Pressing a joystick-only pin (Up / Down / Fire, physically absent on CX30 paddles) sets `gpio_auto_joy_override[port] = 1` and snapshots `POT0`/`POT1` → **Joystick**.
6. Turning a paddle knob by `>= 8` POT counts while joystick-only pins are released clears the override → **Paddles**.
7. Manual `joyN_mode=paddles` overrides Stella's `Controller_Left` / `Controller_Right` property via `Console::reloadControllers()` so unrecognized homebrew paddle ROMs work immediately.

---

## 4. FinalBurn Neo Full + Paddles (`FBNeoFullPad`) Integration

`FBNeoFullPad` (`src/fbneofullpad/`) shares the exact same Dual DE-9 GPIO pinout (plus optional 2nd fire button on `GPIO 24/26`), RP2040-Zero UART3 (`GPIO 9`, 921,600 baud) 6-byte binary protocol, and per-port hot-plug auto-detection state machine as `BM800Pad` and `BM2600Pad`:

- **4-Player Multi-Interface Routing (`src/fbneofullpad/input.cpp`):**
  - `POT0..POT3` map to Players 1–4 (`port 0..3`), with `J1/J2` Pin 3 (Left) and Pin 4 (Right) mapped exclusively to Paddle A / B Fire (`RETRO_DEVICE_ID_JOYPAD_B` / `MOUSE_LEFT` / `POINTER_PRESSED`) without leaking Left/Right directions.
  - Feeds `RETRO_DEVICE_MOUSE` (zero-jump fractional relative spinner deltas across the full `0..228` POT travel), `RETRO_DEVICE_ANALOG` (`LEFT X`), and `RETRO_DEVICE_POINTER` using sensitivity scaling (`authentic` / `Normal 1.0x`, `wide` / `Wide 1.35x`, optional `paddle_invert`).
  - Automatically switches FBNeo port devices via `RETRO_ENVIRONMENT_SET_CONTROLLER_INFO` / `retro_set_controller_port_device()` to `"Mouse (ball only)"` when a GPIO paddle is active on a player port (when `paddle_mode=auto` or `mouse`) and back to `"Classic"` for joysticks/gamepads.
  - Falls back to a physical USB mouse on `port 0` when GPIO Paddle 0 is inactive, and retains full 4-player USB gamepads (with dual analog sticks and `L2/R2/L3/R3`).
- **Per-Game Configs (`src/fbneofullpad/gamecfg.cpp`):**
  - Stored in `SD:/fbneofullpad/configs/<romname>.cfg` (with `warlords.cfg` pre-seeded to `paddle_range=wide`).
  - Partial overrides merge over global `SD:/fbneofullpad.cfg` on ROM load without leaking into global settings on reboot/power-off.
