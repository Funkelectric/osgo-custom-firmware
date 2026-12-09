# OSGO — Custom Firmware (Sarmiento Audio Bazar)

A ground-up, real-time custom C++ firmware for the **OSGO v002** 6HP Eurorack module (Arduino Nano / ATmega328P + `128×64` I2C OLED), transforming the original Scope-O-Matic oscilloscope into a fast, multi-mode modular utility inspired by dark Material Design (`@oled_material_dark`) and specifically zoned for dual-color (`16 px` yellow header / `48 px` blue viewport) `SSD1306` / `SH1106` OLEDs.

> **Version History:** See [CHANGELOG.md](CHANGELOG.md) for detailed release notes, memory footprints, and optimizations across versions.

---

## Screen Gallery (`128×64` Dual-Color OLED)

Pixel-accurate renders of the live firmware screens aligned to the `y = 0..15` yellow header band and `y = 16..63` blue main viewport:

| Boot Splash (4s, Auto-Versioned) | 1. Audio Scope (Auto-Trig) |
| :---: | :---: |
| ![Boot Splash](docs/screenshots/01_splash.png) | ![Audio Scope](docs/screenshots/02_scope.png) |

| 2. Chromatic Tuner | 3. FFT Spectrum Analyzer |
| :---: | :---: |
| ![Chromatic Tuner](docs/screenshots/03_tuner.png) | ![FFT Spectrum](docs/screenshots/04_fft.png) |

| 4. CV / LFO Roll (Strip Chart) | 5. CLK / BPM (Clock & Gate) |
| :---: | :---: |
| ![CV Roll](docs/screenshots/05_roll.png) | ![CLK BPM](docs/screenshots/07_clk.png) |

| 6. VU / DYN (Gain-Staging & DC) | 7. BAYER FIRE (Audio Flames) |
| :---: | :---: |
| ![VU DYN](docs/screenshots/08_vu.png) | ![Bayer Fire](docs/screenshots/09_fire.png) |

| 8. BASS BOT (Audio Mascot) | 9. Quick Mode Menu |
| :---: | :---: |
| ![Bass Bot](docs/screenshots/10_bot.png) | ![Quick Mode Menu](docs/screenshots/06_menu.png) |

---

## Features & Modes

1. **Audio Scope (`AUTO-TRIG` & `ONE-SHOT`):**
   - Bare-metal 8-bit `ADLAR` ADC capture (`ADCSRA` prescalers `/8` through `/128`, up to ~150 kHz free-running).
   - Dynamic-midpoint **Schmitt trigger** with hysteresis and 48 ms timeout (or `NORM` wait mode) + **One-Shot Transient Capture** (`ARM •`) on long-press `HOLD`.
   - Continuous vertical-segment framebuffer rendering (`drawVSegment`) with live `Vpp` estimation and zero-crossing `Hz` + musical note readout.
   - Auto-hiding HUD (`1.8 s` inactivity, configurable as `AUTO` / `ALWAYS` / `FULL`).
2. **Chromatic Tuner:**
   - Two-stage adaptive **AMDF autocorrelation** (`~19.2 kHz` mid/high pass + `~4.8 kHz` bass VCO pass) with parabolic sub-sample interpolation.
   - Large geometric note readout (`A4`, `C#3`), cents deviation (`-50..+50¢`) with sliding needle indicator, exact frequency (`439.5 Hz`), and `LOCKED` badge when stable within `±5¢`.
3. **FFT Spectrum Analyzer:**
   - 128-point radix-2 fixed-point FFT (`int8_t` in-place) with `PROGMEM` Hann window and integer auto-gain.
   - 32 vertical bands with decaying floating peak-hold dots, selectable span (`20 kHz` / `10 kHz` / `5 kHz`), and live `PEAK: XXXHz` readout.
4. **CV / LFO Roll (Strip Chart):**
   - 4× oversampled continuous right-to-left strip chart (`50ms/d` to `2.0s/d`) with live session timer and `MAX / MIN` voltage readout relative to resting zero.
5. **CLK / BPM (Clock, Gate & Duty Analyzer):**
   - High-rate `250 µs` edge polling catches narrow Eurorack triggers, displaying live BPM (`128.4 BPM`), period (`ms`), selectable divider/PPQN (`x1`, `/2`, `/4`, `24P`), scrolling gate timeline, pulse width (`PW`), and duty cycle (`%`).
6. **VU / DYN (Gain-Staging & DC Bias Meter):**
   - Logarithmic `-24 dB .. 0 dB` Peak + RMS bar meters with floating peak-hold tick, `CLIP!` rail latch, `Vpp`, and `DC` offset readout (`±X.XXV`).
7. **BAYER FIRE (Audio-Stoked Cellular Flames):**
   - DOOM-style `32×8` cellular heat grid rendered through a `4×4` Bayer ordered dither matrix in `PROGMEM`, stoked by bass/RMS energy and hi-hat sparks (`1x`/`2x`/`4x` sensitivity).
8. **BASS BOT (Audio-Reactive Synth Mascot):**
   - CV/LFO-tracking eyes, kick-synced winks, live oscilloscope mouth, and reactive yellow mood pill (`SLEEP` / `GROOVE` / `KICK!` / `ACID!`).
9. **Quick Mode Menu & Persistent Settings:**
   - Scrollable pill menu for switching all 8 live modes (each with a custom `1.5 s` skippable transition splash showing a unique icon and `^`/`v` control hint) and configuring `HUD` (`AUTO`/`ALWAYS`/`FULL`), `TRIG EDGE` (`RISE`/`FALL`), `TRIG MODE` (`AUTO`/`NORM`), `OLED` (`SSD1306`/`SH1106`), `ADC REF` (`1.1V`/`5.0V`), `FLIP 180°`, and `ZERO CAL`.
   - Saved in ATmega328P EEPROM via a **16-slot checksummed wear-leveling ring** with 3.5 s deferred writes.

---

## Hardware Pinout (OSGO v002)

Verified directly against the **OSGO v002 PCB Gerber files** (`Gerber_osgo_front_v002` in `maasijam/eurorack`):

| Function | Arduino Nano Pin | MCU Port | Notes |
| :--- | :---: | :---: | :--- |
| **`SEL` (`SW1`, top button)** | `D8` | `PB0` | Active LOW, internal pull-up |
| **`^` UP (`SW2`, 2nd button)** | `D9` | `PB1` | Active LOW, internal pull-up *(swapped vs Scope-O-Matic `setup()` comment)* |
| **`v` DOWN (`SW3`, 3rd button)** | `D10` | `PB2` | Active LOW, internal pull-up |
| **`HOLD` (`SW4`, bottom button)** | `D11` | `PB3` | Active LOW, internal pull-up |
| **Button Diode-OR IRQ** | `D2` | `PD2` | `D1..D4` (`1N4148`) cathode-OR |
| **Signal Input (`IN`)** | `A0` | `PC0` (`ADC0`) | `IN` → `RV1` (`B100K`) → `R1` (`100k`), biased by `R2` (`560k`/`+5V`) & `R3` (`100k`/`GND`) |
| **OLED `SDA` / `SCL`** | `A4` / `A5` | `PC4` / `PC5` | Hardware TWI @ `800 kHz` (auto-fallback `400 kHz`), I2C addr `0x3C` |
| **Status LED** | `D13` | `PB5` | Onboard Nano LED (acquisition / tuner lock indicator) |
| **`D12` (1/10 atten)** | `D12` | `PB4` | **Unconnected** on OSGO v002 (attenuation is via `RV1` panel pot) |

---

## 4-Button Controls

| Button | Action | Live Modes (`Scope` / `Tuner` / `FFT` / `Roll`) | Quick Mode Menu / Settings |
| :--- | :--- | :--- | :--- |
| **`SEL`** | **Short press** | Open Quick Mode Menu | Confirm mode / toggle setting |
| **`SEL`** | **Long press** (`550 ms`) | Cycle HUD (`AUTO` → `ALWAYS` → `FULL`) | Exit straight back to live mode |
| **`^` / `v`** | **Press / Hold** | Adjust timebase (`Scope` / `Roll`), span (`FFT`), divider (`CLK`), ref (`VU`), or gain (`Fire` / `Bot`) | Navigate items (with auto-repeat) |
| **`HOLD`** | **Short press** | Freeze / unfreeze display (or cancel `ARM`) | Back / cancel |
| **`HOLD`** | **Long press** (`550 ms`) | Arm **One-Shot Transient Capture** (`Scope` only) | — |

---

## Architecture & Resource Budget (ATmega328P)

- **Zero `Wire.h` / `Adafruit_GFX` bloat:** Custom direct TWI driver (`800 kHz` with automatic `400 kHz` fallback) and direct `1024`-byte framebuffer save ~160 bytes of SRAM.
- **Shared 256-byte DSP Union (`g_dsp`):** Scope, Tuner, FFT (`int8_t re[128] + im[128]`), and Roll share one 256-byte buffer.
- **Memory Footprint (`nanoatmega328`, `v1.0.5`):**
  - **SRAM:** `1477 / 2048` bytes (**72.1%**, leaving `571` bytes free for stack; zero dynamic allocation)
  - **Flash:** `30470 / 30720` bytes (**99.2%**)
- **Auto-Versioning:** [scripts/bump_version.py](scripts/bump_version.py) increments the patch version in [version.txt](version.txt) on every PlatformIO build and writes `FW_VERSION_STR` and `FW_BUILD_DATE` (`DD/MM/YYYY`) into `src/build_info.h`.

```text
osgo-custom-firmware/
├── platformio.ini              # nanoatmega328 (57600) & nanoatmega328new (115200)
├── CHANGELOG.md                # Release history & memory benchmarks
├── version.txt                 # Monotonic firmware version counter
├── scripts/
│   ├── bump_version.py         # Pre-build version increment & DD/MM/YYYY date stamp
│   └── package_release.py      # Cross-platform .zip / .tar.gz / .hex packager
├── flash/
│   ├── flash.sh                # macOS / Linux auto-detect avrdude flasher
│   ├── flash.bat / flash.ps1   # Windows 10/11 auto-detect COM & avrdude flasher
│   └── flash_web.html          # Zero-install WebSerial STK500v1 browser flasher
├── src/
│   ├── main.cpp                # State machine, 4-button UX & mode loop
│   ├── config.h                # Hardware pinout, calibration constants & SharedDspBuffer
│   ├── hal/                    # adc_fast, buttons, storage (16-slot EEPROM ring)
│   ├── dsp/                    # pitch (AMDF), fft_fixed (128-pt), analyzers (CLK/VU), visuals (Fire/Bot)
│   └── ui/                     # display (TWI 800kHz + DisplayDriver), widgets, screens, sarmiento_logo
└── docs/
    ├── social_preview.png      # GitHub social preview banner (1280x640)
    ├── splash_mockup.png       # Dual-color OLED boot splash mockup
    └── screenshots/            # Pixel-exact 128x64 dual-color OLED screen captures
```

---

## Easy Flash (Pre-Built Release — Windows, macOS & Linux)

Download the latest bundle from **[Releases](https://github.com/Funkelectric/osgo-custom-firmware/releases)** (`osgo-firmware-vX.Y.Z-win-mac-linux.zip` / `.tar.gz`):

> [!CAUTION]
> **Always disconnect the Eurorack power ribbon cable from the module before plugging in USB** to avoid back-powering the bus or damaging the Arduino Nano regulator.

- **macOS / Linux:** Extract and run `./flash.sh` (auto-detects USB serial port, `avrdude`, and `57600` / `115200` baud).
- **Windows 10/11:** Extract and double-click `flash.bat` (auto-detects `COM` port, `avrdude.exe` / offers `winget` install, and `57600` / `115200` baud).
- **Zero-Install Web Browser (Win / Mac / Linux):** Serve the extracted folder (`python3 -m http.server 8000`) and open `http://localhost:8000/flash_web.html` in **Chrome / Edge / Brave** to flash over WebSerial.

---

## Build & Upload from Source (PlatformIO)

```bash
# Build firmware (auto-increments version & date)
pio run

# Upload to classic / FTDI Arduino Nano (57600 baud bootloader)
pio run -e nanoatmega328 -t upload --upload-port /dev/cu.usbserial-A5069RR4

# Upload to modern Optiboot Arduino Nano (115200 baud bootloader)
pio run -e nanoatmega328new -t upload --upload-port /dev/cu.usbserial-A5069RR4
```

---

## References & Credits

- **OSGO Hardware & PCB Gerbers:** [`maasijam/eurorack`](https://github.com/maasijam/eurorack) (`3u/osgo` — BOM, Gerbers `Gerber_osgo_front_v002`, and panel design)
- **Original Scope-O-Matic Firmware & Schematic:** [`josbouten/Scope-O-Matic`](https://github.com/josbouten/Scope-O-Matic) by Jos Bouten (Zaphod B.)
- **Original Arduino Oscilloscope Basis:** `PMO-RP1` by [Radiopench](http://radiopench.blog96.fc2.com/blog-entry-997.html)
- **Community Build Thread:** [Scope-O-Matic: an Arduino Nano based oscilloscope in Eurorack format](https://lookmumnocomputer.discourse.group/t/scope-o-matic-an-arduino-nano-based-oscilloscope-in-euro-rack-format/1565) (Look Mum No Computer Forum)
- **DSP & Toolchain:** 8-bit fixed-point radix-2 `fix_fft` approach, [PlatformIO](https://platformio.org/), and `avr-gcc` / `avrdude`
- **Custom Firmware, UI/UX & Branding:** **Sarmiento Audio Bazar** (`Funkelectric`)
