# Changelog

All notable changes to the **OSGO v002 Custom Firmware (Sarmiento Audio Bazar)** are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and firmware versions are tracked monotonically via [`version.txt`](version.txt) and [`scripts/bump_version.py`](scripts/bump_version.py).

---

## [Unreleased]

*(Nothing unreleased yet.)*

---

## [1.0.5] — 2026-12-10

**Memory (`nanoatmega328`):** `1477 / 2048 B` SRAM (**72.1%**) · `30470 / 30720 B` Flash (**94.2% → 99.2%**)  
**Release:** [`v1.0.5`](https://github.com/Funkelectric/osgo-custom-firmware/releases/tag/v1.0.5)

### Added
- **Per-Mode 1.5 s Transition Splash Screens (`Screens::renderModeSplash`, `drawModeIcon`):**
  - Displays a dedicated dual-color splash card (`1500 ms`, skippable via button tap after `220 ms` without double-triggering the menu) whenever switching to any of the 8 modes from the Quick Mode Menu.
  - Each mode features a yellow `01/08`–`08/08` index pill + `OSGO` badge and a custom `28×28` geometric icon, title, DSP method, and `^`/`v` control hint in the blue viewport (`0 B` extra static SRAM).

---

## [1.0.4] — 2026-12-10

**Memory (`nanoatmega328`):** `1477 / 2048 B` SRAM (**72.1%**) · `28942 / 30720 B` Flash (**94.2%**)  
**Release:** [`v1.0.4`](https://github.com/Funkelectric/osgo-custom-firmware/releases/tag/v1.0.4)

### Added
- **`BAYER FIRE` Mode (`src/dsp/visuals.h/.cpp`, `Screens::renderFire`):**
  - DOOM-style cellular flame simulation using a persistent `32×8` heat grid inside `g_dsp.wave` (`0 B` extra SRAM) rendered across the blue viewport with a `4×4` Bayer ordered dithering matrix in `PROGMEM` and linear vertical interpolation.
  - Stoked by `64` fast ADC scalar reads per frame (preserving `g_dsp.wave` in-place) with high-frequency slew sparks for hi-hats/transients and selectable `1x`/`2x`/`4x` sensitivity (`^`/`v`).
- **`BASS BOT` Mode (`src/dsp/visuals.h/.cpp`, `Screens::renderBot`):**
  - Audio-reactive modular robot visualizer with CV/LFO-tracking pupils, kick/transient wink detector, live `64`-sample waveform mouth, and dynamic yellow mood pill (`SLEEP` / `GROOVE` / `KICK!` / `ACID!`).
- **Screen Captures & Packaging:** Added `docs/screenshots/09_fire.png` and `docs/screenshots/10_bot.png`, updated Quick Mode Menu to 9 scrollable items, persisted `visSensIdx` in 4-bit packed `AppSettings` (keeping `EepromRecord` within 16 bytes), and shipped cross-platform release bundle (`flash.sh`, `flash.bat`, `flash.ps1`, `flash_web.html`, `package_release.py`, `.github/workflows/release.yml`).

---

## [1.0.3] — 2026-12-09

**Memory (`nanoatmega328`):** `1475 / 2048 B` SRAM (**72.0%**) · `26266 / 30720 B` Flash (**85.5%**)  
**Release:** [`v1.0.3`](https://github.com/Funkelectric/osgo-custom-firmware/releases/tag/v1.0.3)

### Added
- **`CLK / BPM` Mode (`src/dsp/analyzers.h/.cpp`, `Screens::renderClk`):**
  - High-rate `250 µs` ADC polling via `AdcFast::readFast8()` captures narrow Eurorack triggers & clocks with adaptive Schmitt thresholding.
  - Displays live tempo (`BPM`), period (`ms`), selectable clock divider/PPQN (`x1`, `/2`, `/4`, `24P`), pulse width (`PW` in `ms`), duty cycle (`%`), and a live scrolling square-wave gate timeline (`g_dsp.wave`).
- **`VU / DYN` Mode (`src/dsp/analyzers.h/.cpp`, `Screens::renderVu`):**
  - Free-running `~9.6 kHz` `256`-sample capture computing Peak, unsigned integer RMS (`isqrt16`), `-24 dB .. 0 dB` concentric capsule bar meters with decaying peak-hold tick, `CLIP!` rail latch, `Vpp`, and `DC` bias (`±X.XXV`).
  - `^` / `v` toggles `1.1V` / `5.0V` ADC reference; `HOLD` freezes or clears the clip latch.
- **Scrollable Quick Mode Menu (`Screens::renderQuickMenu`):** Expanded to 7 items (`AUDIO SCOPE`, `CHROMATIC TUNER`, `FFT SPECTRUM`, `CV ROLL`, `CLK / BPM`, `VU / DYN METER`, `SETTINGS`) with shared list navigation and scrollbar rendering.
- **Screen Captures:** Added `docs/screenshots/07_clk.png` and `docs/screenshots/08_vu.png` plus updated `README.md`.

### Changed
- **Shared `ModeCache` Union (`src/main.cpp`):** Consolidated separate per-mode result structs (`scope`, `tuner`, `fft`, `clk`, `vu`) into a single `ModeCache` union, reducing static SRAM from `1480 B` down to `1475 B` even with two additional modes.
- **EEPROM Schema `v2` (`src/hal/storage.cpp`):** Added persisted `clkDivIdx` inside the existing 16-byte wear-leveling ring record.
- **Shared Menu Helpers (`src/ui/screens.cpp`, `src/main.cpp`):** Extracted `updateListNavigation()`, `drawMenuRow()`, and `drawMenuScrollbar()`.

---

## [1.0.2] — 2026-12-09

**Memory (`nanoatmega328`):** `1480 / 2048 B` SRAM (**72.3%**) · `22284 / 30720 B` Flash (**72.5%**)

### Changed & Optimized
- **Single-Burst `SSD1306` TWI Flush & Bus Recovery (`src/ui/display.cpp`, `src/ui/display.h`):**
  - Added `waitTwsto()` in `twiStop()` to prevent `START`/`STOP` race conditions, and `TWCR = 0` peripheral reset inside `twiInit()` on bus recovery / 400 kHz fallback.
  - Switched `SSD1306` to Horizontal Addressing Mode (`0x20, 0x00`) to stream all 1024 bytes in one continuous I2C burst (retaining Page Addressing + 2-column offset for `SH1106`).
  - Removed virtual dispatch from `OledI2cDisplay`, reclaiming `40 B` of SRAM (`.data` vtable) and eliminating `icall` overhead in pixel primitives.
- **Zero-Jitter Free-Running ADC (`src/dsp/fft_fixed.cpp`, `src/dsp/pitch.cpp`):** Replaced `micros()`-polled burst intervals in FFT (`26/52/104 µs`) and Tuner Pass 1 (`52 µs`) with hardware free-running mode (`ADATE`).
- **AMDF Cache (`src/dsp/pitch.cpp`):** Reused the `(prev, curr, next)` triple from `findBestLag()` during parabolic sub-sample interpolation instead of recomputing `amdfLag` three times; removed unused `<stdio.h>`.
- **HAL Deduplication (`src/hal/adc_fast.cpp`):** Extracted shared `schmittStep()` and `computeMinMax()` helpers across `captureScope()` and `pollOneShot()`, and removed unused `s_refMode` and `m_flip`.

### Documentation
- Added `1280×640` GitHub social preview banner (`docs/social_preview.png`).

---

## [1.0.1] — 2026-12-09

**Memory (`nanoatmega328`):** `1533 / 2048 B` SRAM (**74.9%**) · `23740 / 30720 B` Flash (**77.3%**)

### Added
- **Sarmiento Audio Bazar Boot Splash (`src/ui/sarmiento_logo.h`, `src/ui/screens.cpp`, `src/main.cpp`):**
  - Custom `96×21` 1-bit `sarmiento` wordmark in `PROGMEM` (`252 B` Flash, `0 B` SRAM), `OSGO` yellow header pill, `AUDIO BAZAR` subtitle, and dynamic version + `DD/MM/YYYY` build date displayed for `4000 ms` on boot.
- **Automatic Per-Build Versioning (`scripts/bump_version.py`, `version.txt`, `src/build_info.h`):** PlatformIO `pre:` script automatically increments the patch version and stamps `FW_VERSION_STR` and `FW_BUILD_DATE` (`DD/MM/YYYY`) on every non-clean build.
- **Documentation & Repository:** Initialized GitHub repository `Funkelectric/osgo-custom-firmware` with full `README.md`, pixel-accurate dual-color OLED screen gallery (`docs/screenshots/01_splash.png` – `06_menu.png`), PCB pinout documentation, and upstream references.

---

## [1.0.0] — 2026-12-09

**Memory (`nanoatmega328`):** `1533 / 2048 B` SRAM (**74.9%**) · `23084 / 30720 B` Flash (**75.1%**)

### Added
- **Initial Custom Firmware Rewrite for OSGO v002 (`ATmega328P` @ 16 MHz):**
  - Verified PCB pinout directly from `maasijam/eurorack` (`Gerber_osgo_front_v002`): `D8` (`SEL`), `D9` (`^`), `D10` (`v`), `D11` (`HOLD`), `D2` (diode-OR IRQ), `A0` (`ADC0`), `A4`/`A5` (I2C OLED), `D13` (LED).
  - **HAL:** 8-bit `ADLAR` fast ADC engine with Schmitt trigger + hysteresis + 48 ms timeout + One-Shot transient capture (`src/hal/adc_fast.cpp`); non-blocking port-B button debouncer with short/long press & auto-repeat (`src/hal/buttons.cpp`); 16-slot checksummed EEPROM ring buffer with 3.5 s deferred writes (`src/hal/storage.cpp`).
  - **DSP:** Shared `256 B` `SharedDspBuffer` union; dual-band AMDF autocorrelation Chromatic Tuner (`src/dsp/pitch.cpp`); 128-point radix-2 fixed-point FFT with Hann window & peak-hold (`src/dsp/fft_fixed.cpp`).
  - **UI & Display:** Direct hardware TWI OLED driver (`800 kHz` with `400 kHz` fallback, `SSD1306` / `SH1106`, `0°` / `180°` flip, zero `Wire.h` RAM overhead); `@oled_material_dark` widgets & bitmap fonts (`src/ui/widgets.cpp`); 4 live modes (**Audio Scope**, **Chromatic Tuner**, **FFT Spectrum**, **CV / LFO Roll**) plus **Quick Mode Menu** and **Settings**.
  - **Dual-Color OLED Zone Alignment:** Zoned all screens to the physical `y = 0..15` yellow header band and `y = 16..63` blue viewport so waveforms, bars, big notes, and menus never straddle the color boundary.
