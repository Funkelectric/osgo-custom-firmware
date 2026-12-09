#include "pitch.h"
#include "../config.h"
#include "../hal/adc_fast.h"
#include "../hal/buttons.h"
#include <avr/pgmspace.h>
#include <math.h>

namespace {
const char NOTE_0[] PROGMEM = "C";
const char NOTE_1[] PROGMEM = "C#";
const char NOTE_2[] PROGMEM = "D";
const char NOTE_3[] PROGMEM = "D#";
const char NOTE_4[] PROGMEM = "E";
const char NOTE_5[] PROGMEM = "F";
const char NOTE_6[] PROGMEM = "F#";
const char NOTE_7[] PROGMEM = "G";
const char NOTE_8[] PROGMEM = "G#";
const char NOTE_9[] PROGMEM = "A";
const char NOTE_10[] PROGMEM = "A#";
const char NOTE_11[] PROGMEM = "B";

const char *const NOTE_NAMES[12] PROGMEM = {
  NOTE_0, NOTE_1, NOTE_2, NOTE_3, NOTE_4, NOTE_5,
  NOTE_6, NOTE_7, NOTE_8, NOTE_9, NOTE_10, NOTE_11
};

float   s_smoothFreq = 0.0f;
uint8_t s_lockCount  = 0;

// Compute AMDF diff(lag) over 128 samples
uint16_t amdfLag(const uint8_t *buf, uint8_t lag) {
  uint16_t sum = 0;
  for (uint8_t i = 0; i < 128; ++i) {
    uint8_t a = buf[i];
    uint8_t b = buf[i + lag];
    sum += (a > b) ? (uint8_t)(a - b) : (uint8_t)(b - a);
  }
  return sum;
}

// Search AMDF minimum with first-dip octave-rejection heuristic.
// Returns refined lag (> 0) or 0.0f if no periodic minimum found.
float findBestLag(const uint8_t *buf, uint8_t minLag, uint8_t maxLag, uint16_t meanAbsDev) {
  // Store only previous, current, next? We have 128 lags max, compute on the fly
  // First find global minimum across [minLag .. maxLag]
  uint16_t globalMin = 0xFFFF;
  uint8_t  globalLag = 0;

  for (uint8_t lag = minLag; lag <= maxLag; ++lag) {
    uint16_t d = amdfLag(buf, lag);
    if (d < globalMin) {
      globalMin = d;
      globalLag = lag;
    }
  }

  // Must be significantly periodic compared to signal mean abs deviation (128 * meanAbsDev)
  uint16_t sigEnergy = (uint16_t)(meanAbsDev * 128U);
  if (sigEnergy < 256 || globalMin > (uint16_t)(sigEnergy * 0.45f)) {
    return 0.0f;
  }

  // Octave rejection: find the FIRST local minimum that drops below a relaxed threshold
  // (globalMin + 0.18 * (sigEnergy - globalMin)) so we pick fundamental f0 rather than 2*period
  uint16_t thresh = (uint16_t)(globalMin + ((sigEnergy - globalMin) / 6));
  uint16_t prev = amdfLag(buf, minLag);
  uint16_t curr = amdfLag(buf, (uint8_t)(minLag + 1));
  uint8_t chosenLag = globalLag;
  int32_t y0 = 0, y1 = 0, y2 = 0;
  bool haveTriple = false;

  for (uint8_t lag = (uint8_t)(minLag + 1); lag < maxLag; ++lag) {
    uint16_t next = amdfLag(buf, (uint8_t)(lag + 1));
    if (curr <= prev && curr <= next && curr <= thresh) {
      chosenLag = lag;
      y0 = (int32_t)prev;
      y1 = (int32_t)curr;
      y2 = (int32_t)next;
      haveTriple = true;
      break;
    }
    prev = curr;
    curr = next;
  }

  if (chosenLag <= minLag || chosenLag >= maxLag) {
    return (float)chosenLag;
  }

  if (!haveTriple) {
    y0 = (int32_t)amdfLag(buf, (uint8_t)(chosenLag - 1));
    y1 = (int32_t)amdfLag(buf, chosenLag);
    y2 = (int32_t)amdfLag(buf, (uint8_t)(chosenLag + 1));
  }
  int32_t denom = 2L * (y0 - 2L * y1 + y2);
  float delta = 0.0f;
  if (denom > 0) {
    delta = (float)(y0 - y2) / (float)denom;
    if (delta < -0.5f) delta = -0.5f;
    if (delta > 0.5f)  delta = 0.5f;
  }
  return (float)chosenLag + delta;
}
} // namespace

float Pitch::estimateScopeFreq(const uint8_t *buf, uint16_t count, uint32_t totalUs) {
  if (count < 16 || totalUs == 0) return 0.0f;

  uint8_t minV = 255, maxV = 0;
  for (uint16_t i = 0; i < count; ++i) {
    if (buf[i] < minV) minV = buf[i];
    if (buf[i] > maxV) maxV = buf[i];
  }
  uint8_t span = (uint8_t)(maxV - minV);
  if (span < 10) return 0.0f;

  // 3-tap smoothed Schmitt threshold (x3 scale)
  uint16_t mid3 = (uint16_t)(((uint16_t)minV + maxV) * 3U) >> 1;
  uint16_t hyst3 = (uint16_t)(span >> 3) * 3U;
  if (hyst3 < 6) hyst3 = 6;

  bool armed = false;
  float firstCross = 0.0f;
  float lastCross = 0.0f;
  uint16_t cycles = 0;

  uint16_t prev3 = (uint16_t)buf[0] + buf[1] + buf[2];
  for (uint16_t i = 1; i < count - 2; ++i) {
    uint16_t cur3 = (uint16_t)buf[i] + buf[i + 1] + buf[i + 2];
    if (!armed) {
      if (cur3 <= mid3 - hyst3) armed = true;
    } else {
      if (prev3 <= mid3 && cur3 > mid3) {
        float frac = (float)(mid3 - prev3) / (float)(cur3 - prev3);
        float pos = (float)i + frac;
        if (cycles == 0) {
          firstCross = pos;
        } else {
          lastCross = pos;
        }
        cycles++;
        armed = false;
      }
    }
    prev3 = cur3;
  }

  if (cycles < 2 || lastCross <= firstCross) return 0.0f;
  float avgPeriodSamples = (lastCross - firstCross) / (float)(cycles - 1);
  float samplePeriodUs = (float)totalUs / (float)count;
  float freq = 1000000.0f / (avgPeriodSamples * samplePeriodUs);
  if (freq < 10.0f || freq > 20000.0f) return 0.0f;
  return freq;
}

void Pitch::freqToNote(float freqHz, NoteInfo &out) {
  if (freqHz < 20.0f || freqHz > 12000.0f) {
    out.name[0] = '-'; out.name[1] = '-'; out.name[2] = '\0';
    out.cents = 0;
    out.valid = false;
    return;
  }

  // midi = 69 + 12 * log2(freq / 440)
  float semitones = 12.0f * (logf(freqHz / 440.0f) / 0.69314718f);
  float midiFloat = 69.0f + semitones;
  int16_t midiRound = (int16_t)(midiFloat + (midiFloat >= 0.0f ? 0.5f : -0.5f));
  float centsFloat = (midiFloat - (float)midiRound) * 100.0f;

  int8_t c = (int8_t)(centsFloat + (centsFloat >= 0.0f ? 0.5f : -0.5f));
  if (c < -50) c = -50;
  if (c > 50)  c = 50;

  int16_t noteIdx = ((midiRound % 12) + 12) % 12;
  int16_t octave  = (midiRound / 12) - 1;
  if (octave < 0) octave = 0;
  if (octave > 9) octave = 9;

  char base[4];
  const char *ptr = (const char *)pgm_read_ptr(&NOTE_NAMES[noteIdx]);
  strcpy_P(base, ptr);

  if (base[1] == '#') {
    out.name[0] = base[0];
    out.name[1] = '#';
    out.name[2] = (char)('0' + octave);
    out.name[3] = '\0';
  } else {
    out.name[0] = base[0];
    out.name[1] = (char)('0' + octave);
    out.name[2] = '\0';
  }
  out.cents = c;
  out.valid = true;
}

void Pitch::resetTunerState() {
  s_smoothFreq = 0.0f;
  s_lockCount = 0;
}

TunerResult Pitch::analyzeTuner() {
  TunerResult res{};
  freqToNote(0.0f, res.note);

  // Pass 1: Free-running prescaler 64 (~19.23 kHz, 256 samples = 13.3 ms) -> ~160 Hz .. 1920 Hz
  uint32_t totalUs = AdcFast::captureBurst(g_dsp.wave, WAVE_BUF_LEN, 6, 0);
  if (Buttons::anyRawPressed()) return res;

  uint8_t minV = 255, maxV = 0;
  uint32_t sum = 0;
  for (uint16_t i = 0; i < WAVE_BUF_LEN; ++i) {
    uint8_t v = g_dsp.wave[i];
    sum += v;
    if (v < minV) minV = v;
    if (v > maxV) maxV = v;
  }

  if ((maxV - minV) < 8) {
    s_smoothFreq = 0.0f;
    s_lockCount = 0;
    return res;
  }

  uint8_t mean = (uint8_t)(sum >> 8);
  uint16_t absDev = 0;
  for (uint8_t i = 0; i < 128; ++i) {
    uint8_t v = g_dsp.wave[i];
    absDev += (v > mean) ? (uint8_t)(v - mean) : (uint8_t)(mean - v);
  }
  uint16_t meanAbsDev = (uint16_t)(absDev >> 7);

  res.hasSignal = true;
  float lag = findBestLag(g_dsp.wave, 10, 120, meanAbsDev);

  // Pass 2: If no period found in mid/high band, sample at ~4.8 kHz (208 us) for bass VCOs (38..350 Hz)
  if (lag <= 0.0f) {
    totalUs = AdcFast::captureBurst(g_dsp.wave, WAVE_BUF_LEN, 6, 208);
    if (Buttons::anyRawPressed()) return res;

    sum = 0;
    for (uint16_t i = 0; i < WAVE_BUF_LEN; ++i) sum += g_dsp.wave[i];
    mean = (uint8_t)(sum >> 8);
    absDev = 0;
    for (uint8_t i = 0; i < 128; ++i) {
      uint8_t v = g_dsp.wave[i];
      absDev += (v > mean) ? (uint8_t)(v - mean) : (uint8_t)(mean - v);
    }
    meanAbsDev = (uint16_t)(absDev >> 7);
    lag = findBestLag(g_dsp.wave, 12, 126, meanAbsDev);
  }

  if (lag <= 0.0f || totalUs == 0) {
    s_lockCount = 0;
    return res;
  }

  float fsHz = (float)WAVE_BUF_LEN * 1000000.0f / (float)totalUs;
  float rawFreq = fsHz / lag;
  if (rawFreq < 25.0f || rawFreq > 3500.0f) {
    s_lockCount = 0;
    return res;
  }

  // Smooth frequency if within ~1.5 semitones of previous reading, else snap immediately
  if (s_smoothFreq > 0.0f && fabsf(rawFreq - s_smoothFreq) < (s_smoothFreq * 0.09f)) {
    s_smoothFreq = s_smoothFreq * 0.65f + rawFreq * 0.35f;
    if (s_lockCount < 10) s_lockCount++;
  } else {
    s_smoothFreq = rawFreq;
    s_lockCount = 1;
  }

  res.freqHz = s_smoothFreq;
  freqToNote(res.freqHz, res.note);
  res.locked = (res.note.valid && s_lockCount >= 3 && abs(res.note.cents) <= 5);
  return res;
}
