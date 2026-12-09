#include "visuals.h"
#include "../hal/adc_fast.h"
#include "../hal/buttons.h"
#include <avr/pgmspace.h>

namespace {
// 4x4 Bayer ordered dithering matrix scaled to 0..15
const uint8_t BAYER_4X4[16] PROGMEM = {
   0,  8,  2, 10,
  12,  4, 14,  6,
   3, 11,  1,  9,
  15,  7, 13,  5
};

uint8_t s_rng = 0xA5;
uint8_t s_botPrevSpan = 0;
uint8_t s_botBlink = 0;

inline uint8_t fastRand() {
  s_rng ^= (uint8_t)(s_rng << 3);
  s_rng ^= (uint8_t)(s_rng >> 5);
  s_rng ^= (uint8_t)(s_rng << 1);
  if (s_rng == 0) s_rng = 0x5D;
  return s_rng;
}
} // namespace

uint8_t Visuals::getFireBayerThreshold(uint8_t x, uint8_t y) {
  return pgm_read_byte(&BAYER_4X4[((y & 3) << 2) | (x & 3)]);
}

void Visuals::resetFire() {
  for (uint16_t i = 0; i < WAVE_BUF_LEN; ++i) {
    g_dsp.wave[i] = 0;
  }
}

FireResult Visuals::stepFire(uint8_t sensIdx) {
  FireResult res{};

  // Sample 64 fast ADC readings into scalars so g_dsp.wave (32x8 heat grid) stays intact
  uint8_t minV = 255, maxV = 0, prev = AdcFast::readFast8();
  uint16_t hfSum = 0;
  for (uint8_t i = 0; i < 64; ++i) {
    uint8_t v = AdcFast::readFast8();
    if (v < minV) minV = v;
    if (v > maxV) maxV = v;
    uint8_t dv = (v > prev) ? (uint8_t)(v - prev) : (uint8_t)(prev - v);
    hfSum += dv;
    prev = v;
  }

  uint8_t span = (maxV > minV) ? (uint8_t)(maxV - minV) : 0;
  uint8_t shift = (sensIdx > 2) ? 2 : sensIdx; // 0=1x, 1=2x, 2=4x
  uint16_t scaled = (uint16_t)span << (1 + shift);
  if (scaled > 255) scaled = 255;

  uint8_t energy = (uint8_t)scaled;
  uint16_t hfAvg = hfSum >> 4; // Hi-hat / transient spark factor
  if (hfAvg > 64) hfAvg = 64;

  res.peakPct = (uint8_t)(((uint16_t)energy * 100U) / 255U);
  res.sparkHits = (uint8_t)hfAvg;

  // 1. Seed bottom row (row 7) across 32 columns with subtle rolling ember shape + sparks
  uint8_t *grid = g_dsp.wave;
  uint8_t baseRow = (FIRE_ROWS - 1) * FIRE_COLS;
  for (uint8_t x = 0; x < FIRE_COLS; ++x) {
    // Gentle dual-tongue profile higher near center & flanks
    uint8_t edgeDist = (x < 16) ? x : (uint8_t)(31 - x);
    uint8_t profile = (uint8_t)(160 + (edgeDist * 5));
    uint16_t heat = ((uint16_t)energy * profile) >> 8;
    // Inject hi-hat sparks randomly on bottom embers
    if (energy > 12 && (fastRand() & 0x07) == 0) {
      heat += (uint16_t)(hfAvg + (fastRand() & 0x1F));
    }
    if (heat > 255) heat = 255;
    // Smooth temporal ember blend
    grid[baseRow + x] = (uint8_t)(((uint16_t)grid[baseRow + x] + heat) >> 1);
  }

  // 2. Propagate upward (rows 0..6) with wind drift & cooling
  for (uint8_t r = 0; r < FIRE_ROWS - 1; ++r) {
    uint8_t dstOff = (uint8_t)(r * FIRE_COLS);
    uint8_t srcOff = (uint8_t)((r + 1) * FIRE_COLS);
    for (uint8_t x = 0; x < FIRE_COLS; ++x) {
      uint8_t xl = (x == 0) ? 0 : (uint8_t)(x - 1);
      uint8_t xr = (x == FIRE_COLS - 1) ? (FIRE_COLS - 1) : (uint8_t)(x + 1);
      uint16_t sum = (uint16_t)grid[srcOff + xl] +
                     ((uint16_t)grid[srcOff + x] << 1) +
                     (uint16_t)grid[srcOff + xr];
      uint8_t avg = (uint8_t)(sum >> 2);
      uint8_t cool = (uint8_t)(14 + (fastRand() & 0x1B));
      if (energy < 10) cool += 20;
      grid[dstOff + x] = (avg > cool) ? (uint8_t)(avg - cool) : 0;
    }
  }

  return res;
}

void Visuals::resetBot() {
  s_botPrevSpan = 0;
  s_botBlink = 0;
}

BotResult Visuals::stepBot(uint8_t sensIdx) {
  BotResult res{};

  // Capture 128 samples at ~19.2 kHz (free-running prescaler 64) for crisp mouth waveform
  AdcFast::captureBurst(g_dsp.wave, 128, 6, 0);
  if (Buttons::anyRawPressed()) return res;

  uint8_t minV = 255, maxV = 0;
  uint16_t sum = 0;
  for (uint8_t i = 0; i < 128; ++i) {
    uint8_t v = g_dsp.wave[i];
    sum += v;
    if (v < minV) minV = v;
    if (v > maxV) maxV = v;
  }

  uint8_t mean = (uint8_t)(sum >> 7);
  uint8_t span = (maxV > minV) ? (uint8_t)(maxV - minV) : 0;
  uint8_t shift = (sensIdx > 2) ? 2 : sensIdx;
  uint16_t ampSpan = (uint16_t)span << shift;
  if (ampSpan > 255) ampSpan = 255;

  // Kick / transient blink detector
  if (ampSpan > (uint16_t)s_botPrevSpan + 24U && ampSpan > 35U) {
    s_botBlink = 4;
  } else if (s_botBlink > 0) {
    s_botBlink--;
  }
  s_botPrevSpan = (uint8_t)ampSpan;

  // Map DC / LFO offset vs resting bias into pupil tracking (-4..+4 px)
  int16_t zeroAdc = ((g_cfg.adcRef == ADC_REF_1V1) ? 95 : 21) + g_cfg.zeroOffset;
  int16_t ex = ((int16_t)mean - zeroAdc) >> 3;
  if (ex < -4) ex = -4;
  if (ex > 4)  ex = 4;

  // Subtle vertical pupil bounce on loudness
  int8_t ey = (ampSpan > 110) ? -1 : 0;

  res.minVal = minV;
  res.maxVal = maxV;
  res.spanAdc = (uint8_t)ampSpan;
  res.eyeX = (int8_t)ex;
  res.eyeY = ey;
  res.blinkCnt = s_botBlink;

  if (span < 8) {
    res.mood = 0; // SLEEP
  } else if (s_botBlink > 0) {
    res.mood = 2; // KICK!
  } else if (ampSpan > 110) {
    res.mood = 3; // ACID!
  } else {
    res.mood = 1; // GROOVE
  }

  return res;
}
