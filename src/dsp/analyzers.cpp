#include "analyzers.h"
#include "../hal/adc_fast.h"
#include "../hal/buttons.h"
#include <Arduino.h>
#include <avr/pgmspace.h>
#include <math.h>

namespace {
const char DIV_0[] PROGMEM = "x1";
const char DIV_1[] PROGMEM = "/2";
const char DIV_2[] PROGMEM = "/4";
const char DIV_3[] PROGMEM = "24P";

const char *const CLK_DIV_LABELS[4] PROGMEM = { DIV_0, DIV_1, DIV_2, DIV_3 };
const uint8_t CLK_DIVISORS[4] PROGMEM = { 1, 2, 4, 24 };

// CLK state (compact static footprint: 18 bytes)
uint32_t s_lastRiseUs = 0;
uint32_t s_lastPeriodUs = 0;
uint32_t s_lastHighUs = 0;
uint32_t s_smoothPeriodUs = 0;
bool     s_gateHigh = false;
uint8_t  s_clkMin = 95;
uint8_t  s_clkMax = 95;

// VU state (3 bytes)
uint8_t  s_vuPeakHold = 0;
uint8_t  s_vuClipFrames = 0;

// Fast integer square root for 16-bit input
uint8_t isqrt16(uint16_t x) {
  uint16_t res = 0;
  uint16_t bit = 1U << 14;
  while (bit > x) bit >>= 2;
  while (bit != 0) {
    if (x >= res + bit) {
      x -= res + bit;
      res = (res >> 1) + bit;
    } else {
      res >>= 1;
    }
    bit >>= 2;
  }
  return (uint8_t)res;
}

// Convert linear amplitude (1..127) to bar width (0..maxPx) across -24 dB .. 0 dB
uint8_t ampToDbBar(uint8_t amp, uint8_t maxPx) {
  if (amp <= 3) return 0;
  float db = 20.0f * log10f((float)amp / 126.0f);
  if (db <= -24.0f) return 0;
  if (db >= 0.0f) return maxPx;
  return (uint8_t)(((db + 24.0f) / 24.0f) * (float)maxPx);
}
} // namespace

void Analyzers::resetClk() {
  for (uint8_t i = 0; i < OLED_WIDTH; ++i) g_dsp.wave[i] = 0;
  s_lastRiseUs = 0;
  s_lastPeriodUs = 0;
  s_lastHighUs = 0;
  s_smoothPeriodUs = 0;
  s_gateHigh = false;
  uint8_t rest = AdcFast::readOversampled8();
  s_clkMin = rest;
  s_clkMax = rest;
}

void Analyzers::getClkDivLabel(uint8_t divIdx, char *outBuf, uint8_t maxLen) {
  if (divIdx > 3) divIdx = 0;
  const char *ptr = (const char *)pgm_read_ptr(&CLK_DIV_LABELS[divIdx]);
  strncpy_P(outBuf, ptr, maxLen - 1);
  outBuf[maxLen - 1] = '\0';
}

ClkResult Analyzers::sampleClkWindow(uint8_t divIdx) {
  if (divIdx > 3) divIdx = 0;
  ClkResult res{};

  // Poll ADC every ~250 us over a 32 ms window (128 readings, shifts timeline every 4 ms -> 8 px/frame)
  // This catches narrow Eurorack triggers while updating the scrolling gate timeline smoothly.
  uint32_t winStart = micros();
  uint32_t nextTick = winStart;

  for (uint8_t step = 0; step < 128; ++step) {
    while ((int32_t)(micros() - nextTick) < 0) {
      if (Buttons::anyRawPressed()) break;
    }
    if (Buttons::anyRawPressed()) break;

    uint8_t v = AdcFast::readFast8();
    uint32_t nowUs = micros();

    // Slowly decay envelope bounds so threshold adapts if user turns LEVEL pot
    if (step == 0) {
      if (s_clkMax > s_clkMin + 4) {
        s_clkMin++;
        s_clkMax--;
      }
    }
    if (v < s_clkMin) s_clkMin = v;
    if (v > s_clkMax) s_clkMax = v;

    uint8_t span = (s_clkMax > s_clkMin) ? (uint8_t)(s_clkMax - s_clkMin) : 0;
    if (span >= 14) {
      uint8_t mid = (uint8_t)(((uint16_t)s_clkMin + s_clkMax) >> 1);
      uint8_t hyst = (uint8_t)(span >> 3);
      if (hyst < 4) hyst = 4;
      uint8_t hiTh = (mid < (uint8_t)(255 - hyst)) ? (uint8_t)(mid + hyst) : 255;
      uint8_t loTh = (mid > hyst) ? (uint8_t)(mid - hyst) : 0;

      if (!s_gateHigh && v >= hiTh) {
        s_gateHigh = true;
        if (s_lastRiseUs != 0) {
          uint32_t p = nowUs - s_lastRiseUs;
          if (p >= 15000UL && p <= 2500000UL) {
            s_lastPeriodUs = p;
            if (s_smoothPeriodUs == 0 ||
                (p > (s_smoothPeriodUs >> 1) && p < (s_smoothPeriodUs << 1))) {
              s_smoothPeriodUs = (s_smoothPeriodUs == 0)
                                   ? p
                                   : (uint32_t)((s_smoothPeriodUs * 3UL + p) >> 2);
            } else {
              s_smoothPeriodUs = p;
            }
          }
        }
        s_lastRiseUs = nowUs;
      } else if (s_gateHigh && v <= loTh) {
        s_gateHigh = false;
        if (s_lastRiseUs != 0) {
          s_lastHighUs = nowUs - s_lastRiseUs;
        }
      }
    } else {
      s_gateHigh = false;
    }

    // Shift 1-bit timeline into g_dsp.wave[0..127] every 16 readings (4 ms/pixel -> 512 ms visible)
    if ((step & 0x0F) == 0x0F) {
      for (uint8_t x = 0; x < OLED_WIDTH - 1; ++x) {
        g_dsp.wave[x] = g_dsp.wave[x + 1];
      }
      g_dsp.wave[OLED_WIDTH - 1] = s_gateHigh ? 1 : 0;
    }
    nextTick += 250;
  }

  // Timeout if no rising edge seen for 2.5 s
  if (s_lastRiseUs != 0 && (micros() - s_lastRiseUs) > 2500000UL) {
    s_smoothPeriodUs = 0;
    s_lastPeriodUs = 0;
    s_lastHighUs = 0;
  }

  res.pulseHigh = s_gateHigh;
  if (s_smoothPeriodUs > 0) {
    res.hasSignal = true;
    uint8_t divisor = pgm_read_byte(&CLK_DIVISORS[divIdx]);
    uint32_t effPeriod = s_smoothPeriodUs * (uint32_t)divisor;
    uint32_t bpm10 = 600000000UL / effPeriod;
    if (bpm10 > 9999UL) bpm10 = 9999UL;
    res.bpmX10 = (uint16_t)bpm10;
    res.periodMs = (uint16_t)(effPeriod / 1000UL);

    if (s_lastPeriodUs > 0 && s_lastHighUs > 0 && s_lastHighUs <= s_lastPeriodUs) {
      uint32_t pw10 = s_lastHighUs / 100UL;
      if (pw10 > 9999UL) pw10 = 9999UL;
      res.pwMsX10 = (uint16_t)pw10;
      res.dutyPct = (uint8_t)((s_lastHighUs * 100UL) / s_lastPeriodUs);
    }
  }
  return res;
}

void Analyzers::resetVu() {
  s_vuPeakHold = 0;
  s_vuClipFrames = 0;
}

void Analyzers::clearVuClip() {
  s_vuClipFrames = 0;
}

VuResult Analyzers::analyzeVu() {
  VuResult res{};
  // Free-running prescaler 128 (~9.6 kHz, 256 samples = 26.6 ms window)
  AdcFast::captureBurst(g_dsp.wave, WAVE_BUF_LEN, 7, 0);
  if (Buttons::anyRawPressed()) return res;

  uint8_t minV = 255, maxV = 0;
  uint16_t sum = 0;
  for (uint16_t i = 0; i < WAVE_BUF_LEN; ++i) {
    uint8_t v = g_dsp.wave[i];
    sum += v;
    if (v < minV) minV = v;
    if (v > maxV) maxV = v;
  }
  uint8_t mean = (uint8_t)(sum >> 8);
  uint32_t sumSq = 0;
  for (uint16_t i = 0; i < WAVE_BUF_LEN; ++i) {
    uint8_t v = g_dsp.wave[i];
    uint8_t ad = (v > mean) ? (uint8_t)(v - mean) : (uint8_t)(mean - v);
    sumSq += (uint32_t)ad * (uint32_t)ad;
  }

  uint8_t rmsAdc = isqrt16((uint16_t)(sumSq >> 8));
  uint8_t pUp = (maxV > mean) ? (uint8_t)(maxV - mean) : 0;
  uint8_t pDn = (mean > minV) ? (uint8_t)(mean - minV) : 0;
  uint8_t peakDev = (pUp > pDn) ? pUp : pDn;

  res.spanAdc = (uint8_t)(maxV - minV);
  int16_t zeroAdc = ((g_cfg.adcRef == ADC_REF_1V1) ? 95 : 21) + g_cfg.zeroOffset;
  res.dcDeltaAdc = (int16_t)mean - zeroAdc;

  res.peakBar = ampToDbBar(peakDev, 108);
  res.rmsBar  = ampToDbBar(rmsAdc, 102);

  if (res.peakBar >= s_vuPeakHold) {
    s_vuPeakHold = res.peakBar;
  } else if (s_vuPeakHold > 0) {
    s_vuPeakHold--;
  }
  res.peakHoldBar = s_vuPeakHold;

  if (minV <= 2 || maxV >= 253) {
    s_vuClipFrames = 35; // Hold CLIP! badge for ~1.5 seconds
  } else if (s_vuClipFrames > 0) {
    s_vuClipFrames--;
  }
  res.clipped = (s_vuClipFrames > 0);

  return res;
}
