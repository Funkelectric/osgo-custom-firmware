#pragma once
#include <Arduino.h>
#include <stdint.h>

// ============================================================================
// OSGO v002 Hardware Pinout (verified against Gerber_osgo_front_v002 PCB)
// ============================================================================
// Tactile switches (active LOW with internal pull-ups; cathode-OR diodes to D2)
#define PIN_BTN_SEL   8   // PB0 - SW1 (top button: SEL)
#define PIN_BTN_UP    9   // PB1 - SW2 (2nd button: ^)
#define PIN_BTN_DOWN  10  // PB2 - SW3 (3rd button: v)
#define PIN_BTN_HOLD  11  // PB3 - SW4 (bottom button: HOLD)
#define PIN_BTN_IRQ   2   // PD2 - INT0 diode-OR of SW1..SW4

// Analog input (AC/DC Eurorack IN -> RV1 100k -> R1 100k -> A0, biased by R2 560k/+5V & R3 100k/GND)
#define PIN_ADC_IN    0   // PC0 / ADC0 (A0)

// Status LED (Arduino Nano onboard LED)
#define PIN_LED       13  // PB5

// I2C OLED (A4 = SDA, A5 = SCL)
#define OLED_I2C_ADDR 0x3C
#define OLED_WIDTH    128
#define OLED_HEIGHT   64
#define OLED_FB_SIZE  ((OLED_WIDTH * OLED_HEIGHT) / 8) // 1024 bytes

// I2C Bus Speed (800 kHz target, automatic fallback to 400 kHz if bus error)
#define I2C_CLOCK_FAST     800000UL
#define I2C_CLOCK_FALLBACK 400000UL

// ============================================================================
// Hardware Input Calibration Constants (OSGO v002 resistor network)
// ============================================================================
// With R2=560k to +5V, R3=100k to GND, R1=100k to RV1 wiper (and jack normalized to GND):
// At 0V input, V_A0 ~= 0.41V (approx ADC8 = 95 @ 1.1V ref, 21 @ 5.0V ref).
// V_A0 = 0.410 + 0.459 * V_pot  =>  dV_pot / dV_A0 ~= 2.18
// Scale in millivolts per 8-bit ADC step (post-RV1 attenuator):
//   1.1V ref: 1100 mV / 255 * 2.18 ~= 9.40 mV/step  (full span ~2.40 Vpp @ pot)
//   5.0V ref: 5000 mV / 255 * 2.18 ~= 42.75 mV/step (full span ~10.9 Vpp @ pot)
#define MV_PER_STEP_1V1_X100  940UL   // 9.40 mV per 8-bit step (x100)
#define MV_PER_STEP_5V0_X100  4275UL  // 42.75 mV per 8-bit step (x100)

// ============================================================================
// Timing & Ergonomics Constants
// ============================================================================
#define BTN_DEBOUNCE_MS      22
#define BTN_LONG_PRESS_MS    550
#define BTN_REPEAT_DELAY_MS  380
#define BTN_REPEAT_RATE_MS   90

#define HUD_AUTOHIDE_MS      1800
#define TRIG_TIMEOUT_MS      48
#define EEPROM_SAVE_DELAY_MS 3500

// ============================================================================
// Shared Buffer Architecture (keeps total static SRAM < 75% of 2048 bytes)
// ============================================================================
#define WAVE_BUF_LEN 256
#define FFT_SIZE     128
#define FFT_BANDS    32

enum AppMode : uint8_t {
  MODE_SCOPE    = 0,
  MODE_TUNER    = 1,
  MODE_FFT      = 2,
  MODE_ROLL     = 3,
  MODE_CLK      = 4,
  MODE_VU       = 5,
  MODE_FIRE     = 6,
  MODE_BOT      = 7,
  MODE_MENU     = 8,
  MODE_SETTINGS = 9
};

enum HudMode : uint8_t {
  HUD_AUTO   = 0,
  HUD_ALWAYS = 1,
  HUD_OFF    = 2
};

enum OledDriverType : uint8_t {
  OLED_SSD1306 = 0,
  OLED_SH1106  = 1
};

enum AdcRefMode : uint8_t {
  ADC_REF_1V1 = 0,
  ADC_REF_5V0 = 1
};

enum TrigMode : uint8_t {
  TRIG_AUTO   = 0,
  TRIG_NORMAL = 1
};

struct AppSettings {
  uint8_t mode;          // AppMode (0..5 persisted; menu not persisted)
  uint8_t scopeTimeIdx;  // 0..7
  uint8_t rollTimeIdx;   // 0..5
  uint8_t fftSpanIdx;    // 0..2 (20kHz, 9.6kHz, 4.8kHz)
  uint8_t clkDivIdx  : 4;  // 0..3 (x1, /2, /4, 24PPQ)
  uint8_t visSensIdx : 4;  // 0..2 (1x, 2x, 4x for Fire & Bass Bot)
  uint8_t hudMode;       // HudMode
  uint8_t trigFalling;   // 0 = Rising, 1 = Falling
  uint8_t trigMode;      // TrigMode (Auto / Normal)
  uint8_t oledType;      // OledDriverType (SSD1306 / SH1106)
  uint8_t adcRef;        // AdcRefMode (1.1V / 5.0V)
  uint8_t flipScreen;    // 0 = Normal, 1 = 180 deg
  int8_t  zeroOffset;    // Manual zero offset trim (-32..+32)
};

// Shared 256-byte DSP buffer across modes (never used simultaneously)
union SharedDspBuffer {
  uint8_t wave[WAVE_BUF_LEN]; // Scope (256), Tuner (256), Roll history (128)
  struct {
    int8_t re[FFT_SIZE];      // 128
    int8_t im[FFT_SIZE];      // 128
  } fft;
};

extern SharedDspBuffer g_dsp;
extern uint8_t g_aux32[FFT_BANDS]; // FFT peak-hold (32 B) or Roll scratch
extern AppSettings g_cfg;
