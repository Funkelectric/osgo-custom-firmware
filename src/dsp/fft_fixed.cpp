#include "fft_fixed.h"
#include "../hal/adc_fast.h"
#include "../hal/buttons.h"
#include <avr/pgmspace.h>

namespace {
const char SPAN_0[] PROGMEM = "20 kHz";
const char SPAN_1[] PROGMEM = "10 kHz";
const char SPAN_2[] PROGMEM = "5 kHz";

const char *const SPAN_LABELS[3] PROGMEM = { SPAN_0, SPAN_1, SPAN_2 };

// 96-entry quarter/three-quarter 8-bit sine table for N=128 radix-2 FFT
// sin(2 * pi * k / 128) * 127 for k = 0..95
const int8_t SIN_TBL[96] PROGMEM = {
    0,   6,  12,  19,  25,  31,  37,  43,  49,  54,  60,  65,  71,  76,  81,  85,
   90,  94,  98, 102, 106, 109, 112, 115, 117, 120, 122, 123, 125, 126, 126, 127,
  127, 127, 126, 126, 125, 123, 122, 120, 117, 115, 112, 109, 106, 102,  98,  94,
   90,  85,  81,  76,  71,  65,  60,  54,  49,  43,  37,  31,  25,  19,  12,   6,
    0,  -6, -12, -19, -25, -31, -37, -43, -49, -54, -60, -65, -71, -76, -81, -85,
  -90, -94, -98,-102,-106,-109,-112,-115,-117,-120,-122,-123,-125,-126,-126,-127
};

// Half Hann window (0..63), mirrored for 64..127 (0..127 scale)
const uint8_t HANN_HALF[64] PROGMEM = {
    0,   0,   0,   1,   1,   2,   3,   4,   5,   6,   8,   9,  11,  13,  15,  17,
   19,  21,  24,  26,  29,  32,  34,  37,  40,  43,  46,  49,  53,  56,  59,  62,
   66,  69,  72,  75,  79,  82,  85,  88,  91,  94,  97,  99, 102, 105, 107, 109,
  112, 114, 116, 118, 119, 121, 122, 123, 124, 125, 126, 126, 127, 127, 127, 127
};

inline int8_t getSin(uint8_t idx) {
  idx &= 127;
  if (idx < 96) return (int8_t)pgm_read_byte(&SIN_TBL[idx]);
  return (int8_t)(- (int8_t)pgm_read_byte(&SIN_TBL[idx - 64]));
}

inline int8_t getCos(uint8_t idx) {
  return getSin((uint8_t)(idx + 32));
}

// In-place 128-point radix-2 decimation-in-time fixed-point FFT (based on fix_fft)
void runFixFft128(int8_t fr[], int8_t fi[]) {
  const int16_t n = 128;
  // Bit-reversal permutation
  int16_t mr = 0;
  for (int16_t m = 1; m < n; ++m) {
    int16_t l = n >> 1;
    while (mr + l >= n) l >>= 1;
    mr = (mr % l) + l;
    if (mr > m) {
      int8_t tr = fr[m]; fr[m] = fr[mr]; fr[mr] = tr;
      int8_t ti = fi[m]; fi[m] = fi[mr]; fi[mr] = ti;
    }
  }

  int16_t l = 1;
  uint8_t kStep = 64;
  while (l < n) {
    int16_t istep = l << 1;
    for (int16_t m = 0; m < l; ++m) {
      uint8_t twIdx = (uint8_t)(m * kStep);
      int16_t wr = getCos(twIdx);
      int16_t wi = -getSin(twIdx);

      for (int16_t i = m; i < n; i += istep) {
        int16_t j = i + l;
        // Complex multiply (fr[j], fi[j]) * (wr, wi) >> 7, then >> 1 scaling
        int16_t tr = (wr * (int16_t)fr[j] - wi * (int16_t)fi[j]) >> 8;
        int16_t ti = (wr * (int16_t)fi[j] + wi * (int16_t)fr[j]) >> 8;
        int16_t qr = ((int16_t)fr[i]) >> 1;
        int16_t qi = ((int16_t)fi[i]) >> 1;
        fr[j] = (int8_t)(qr - tr);
        fi[j] = (int8_t)(qi - ti);
        fr[i] = (int8_t)(qr + tr);
        fi[i] = (int8_t)(qi + ti);
      }
    }
    l = istep;
    kStep >>= 1;
  }
}
} // namespace

void FftFixed::resetPeaks() {
  for (uint8_t i = 0; i < FFT_BANDS; ++i) {
    g_aux32[i] = 0;
  }
}

void FftFixed::getSpanLabel(uint8_t spanIdx, char *outBuf, uint8_t maxLen) {
  if (spanIdx > 2) spanIdx = 0;
  const char *ptr = (const char *)pgm_read_ptr(&SPAN_LABELS[spanIdx]);
  strncpy_P(outBuf, ptr, maxLen - 1);
  outBuf[maxLen - 1] = '\0';
}

FftResult FftFixed::analyze(uint8_t spanIdx) {
  FftResult res{};
  if (spanIdx > 2) spanIdx = 0;

  // Span 0: ~38.4 kHz (prescaler 32, interval 26 us -> Nyquist ~19.2 kHz)
  // Span 1: ~19.2 kHz (prescaler 64, interval 52 us -> Nyquist ~9.6 kHz)
  // Span 2: ~9.6 kHz  (prescaler 128, interval 104 us -> Nyquist ~4.8 kHz)
  const uint8_t  adps = (uint8_t)(5 + spanIdx);
  const uint16_t intUs = (uint16_t)(26U << spanIdx);

  // Capture 128 samples into g_dsp.wave[0..127] (temporarily using first half)
  uint32_t totalUs = AdcFast::captureBurst(g_dsp.wave, FFT_SIZE, adps, intUs);
  if (Buttons::anyRawPressed() || totalUs == 0) {
    return res;
  }

  uint32_t fsHz = (uint32_t)FFT_SIZE * 1000000UL / totalUs;
  res.nyquistHz = (uint16_t)(fsHz >> 1);

  // Compute DC mean and peak amplitude
  uint16_t sum = 0;
  uint8_t minV = 255, maxV = 0;
  for (uint8_t i = 0; i < FFT_SIZE; ++i) {
    uint8_t v = g_dsp.wave[i];
    sum += v;
    if (v < minV) minV = v;
    if (v > maxV) maxV = v;
  }
  uint8_t mean = (uint8_t)(sum >> 7);
  uint8_t span = (uint8_t)(maxV - minV);
  res.hasSignal = (span >= 6);

  // Auto-gain integer multiplier (1..8) so modest Eurorack levels remain crisp
  uint8_t gain = 1;
  if (span >= 6) {
    uint8_t half = span >> 1;
    if (half > 0) {
      uint8_t g = (uint8_t)(110 / half);
      if (g > 8) g = 8;
      if (g >= 1) gain = g;
    }
  }

  // Copy into g_dsp.fft.re (same first 128 bytes) with Hann window, zero imaginary half
  for (uint8_t i = 0; i < FFT_SIZE; ++i) {
    int16_t centered = ((int16_t)g_dsp.wave[i] - (int16_t)mean) * (int16_t)gain;
    if (centered > 127) centered = 127;
    if (centered < -127) centered = -127;

    uint8_t wIdx = (i < 64) ? i : (uint8_t)(127 - i);
    uint8_t w = pgm_read_byte(&HANN_HALF[wIdx]);
    g_dsp.fft.re[i] = (int8_t)((centered * (int16_t)w) >> 7);
    g_dsp.fft.im[i] = 0;
  }

  runFixFft128(g_dsp.fft.re, g_dsp.fft.im);

  // Compute magnitudes for bins 1..63 in-place in g_dsp.wave[1..63] (zero stack array!)
  uint8_t *mags = g_dsp.wave;
  mags[0] = 0;
  uint8_t maxMag = 0;
  uint8_t peakBin = 1;

  for (uint8_t k = 1; k < 64; ++k) {
    int8_t r = g_dsp.fft.re[k];
    int8_t im = g_dsp.fft.im[k];
    uint8_t ar = (r < 0) ? (uint8_t)(-r) : (uint8_t)r;
    uint8_t ai = (im < 0) ? (uint8_t)(-im) : (uint8_t)im;
    uint8_t m = (ar > ai) ? (uint8_t)(ar + (ai >> 1)) : (uint8_t)(ai + (ar >> 1));
    mags[k] = m;
    if (m > maxMag) {
      maxMag = m;
      peakBin = k;
    }
  }

  if (res.hasSignal && maxMag >= 2) {
    res.peakHz = (uint16_t)(((uint32_t)peakBin * fsHz) >> 7);
  } else {
    res.peakHz = 0;
  }

  // Group 64 bins -> 32 bars (max of bin pair, scaled to 0..38 px)
  // Slight emphasis on upper bins so harmonic roll-off reads clearly
  for (uint8_t b = 0; b < FFT_BANDS; ++b) {
    uint8_t k0 = (uint8_t)(b * 2);
    if (k0 == 0) k0 = 1; // Skip DC bin 0 for bar 0
    uint8_t k1 = (uint8_t)(b * 2 + 1);
    uint8_t m = (mags[k0] > mags[k1]) ? mags[k0] : mags[k1];
    uint16_t h = (uint16_t)m * 2U;
    if (h > 38) h = 38;
    res.bars[b] = (uint8_t)h;

    // Update peak-hold dot in g_aux32[b]
    if (res.bars[b] >= g_aux32[b]) {
      g_aux32[b] = res.bars[b];
    } else if (g_aux32[b] > 0) {
      g_aux32[b] = (uint8_t)(g_aux32[b] - 1);
    }
  }

  return res;
}
