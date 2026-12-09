#include "adc_fast.h"
#include "buttons.h"
#include <Arduino.h>
#include <avr/pgmspace.h>

namespace {
const char TB_0[] PROGMEM = "200us";
const char TB_1[] PROGMEM = "500us";
const char TB_2[] PROGMEM = "1.0ms";
const char TB_3[] PROGMEM = "2.0ms";
const char TB_4[] PROGMEM = "5.0ms";
const char TB_5[] PROGMEM = "10ms";
const char TB_6[] PROGMEM = "20ms";
const char TB_7[] PROGMEM = "50ms";

const char *const TB_LABELS[8] PROGMEM = {
  TB_0, TB_1, TB_2, TB_3, TB_4, TB_5, TB_6, TB_7
};

struct TimebaseSpec {
  uint8_t  adps;       // Prescaler bits: 3=/8, 4=/16, 5=/32, 6=/64, 7=/128
  uint16_t targetUs;   // 0 = free-running max speed
  uint16_t nSamples;   // 160..256
  bool     realtimeTrig;
};

const TimebaseSpec TB_SPECS[8] PROGMEM = {
  {3,    0, 256, true},   // 200us/div (~6.5 us/sample free-running @ /8)
  {4,    0, 256, true},   // 500us/div (~13 us/sample free-running @ /16)
  {5,   31, 256, true},   // 1.0ms/div (31 us/sample)
  {5,   62, 256, true},   // 2.0ms/div (62 us/sample)
  {6,  156, 256, true},   // 5.0ms/div (156 us/sample)
  {6,  312, 160, false},  // 10ms/div  (312 us/sample)
  {7,  625, 160, false},  // 20ms/div  (625 us/sample)
  {7, 1562, 160, false}   // 50ms/div  (1562 us/sample)
};

AdcRefMode s_refMode = ADC_REF_1V1;
uint8_t s_prevMin = 80;
uint8_t s_prevMax = 120;
bool s_oneShotArmed = false;
uint8_t s_oneShotBase = 95;

inline uint8_t readSingle8(uint8_t adps) {
  ADCSRA = (uint8_t)((1 << ADEN) | (1 << ADSC) | (adps & 0x07));
  while (ADCSRA & (1 << ADSC)) {
  }
  return ADCH;
}

inline void startFreeRun(uint8_t adps) {
  ADCSRB = 0; // Free Running mode (ADTS2:0 = 0)
  ADCSRA = (uint8_t)((1 << ADEN) | (1 << ADATE) | (1 << ADIF) | (adps & 0x07));
  ADCSRA |= (1 << ADSC);
}

inline uint8_t nextFreeRunSample() {
  while (!(ADCSRA & (1 << ADIF))) {
  }
  uint8_t v = ADCH;
  ADCSRA |= (1 << ADIF);
  return v;
}

inline void stopFreeRun() {
  ADCSRA &= (uint8_t)~(1 << ADATE);
  while (ADCSRA & (1 << ADSC)) {
  }
}
} // namespace

void AdcFast::init(AdcRefMode refMode) {
  // Disable digital input buffer on ADC0 to minimize switching noise
  DIDR0 |= (1 << ADC0D);
  setReference(refMode);
}

void AdcFast::setReference(AdcRefMode refMode) {
  s_refMode = refMode;
  uint8_t refs = (refMode == ADC_REF_1V1)
                   ? (uint8_t)((1 << REFS1) | (1 << REFS0))
                   : (uint8_t)(1 << REFS0);
  ADMUX = (uint8_t)(refs | (1 << ADLAR) | (PIN_ADC_IN & 0x07));
  // Let reference capacitor settle and discard first conversions
  delayMicroseconds(250);
  (void)readSingle8(6);
  (void)readSingle8(6);
}

void AdcFast::getTimebaseLabel(uint8_t idx, char *outBuf, uint8_t maxLen) {
  if (idx > 7) idx = 3;
  const char *ptr = (const char *)pgm_read_ptr(&TB_LABELS[idx]);
  strncpy_P(outBuf, ptr, maxLen - 1);
  outBuf[maxLen - 1] = '\0';
}

uint32_t AdcFast::captureBurst(uint8_t *dst, uint16_t count, uint8_t adpsBits, uint16_t intervalUs) {
  uint32_t t0, t1;
  if (intervalUs == 0) {
    startFreeRun(adpsBits);
    (void)nextFreeRunSample(); // discard stale in-flight conversion
    t0 = micros();
    for (uint16_t i = 0; i < count; ++i) {
      dst[i] = nextFreeRunSample();
    }
    t1 = micros();
    stopFreeRun();
  } else {
    t0 = micros();
    uint32_t nextT = t0;
    for (uint16_t i = 0; i < count; ++i) {
      while ((int32_t)(micros() - nextT) < 0) {
      }
      dst[i] = readSingle8(adpsBits);
      nextT += intervalUs;
    }
    t1 = micros();
  }
  return t1 - t0;
}

uint8_t AdcFast::readOversampled8() {
  uint16_t sum = 0;
  for (uint8_t i = 0; i < 4; ++i) {
    sum += readSingle8(6);
  }
  return (uint8_t)((sum + 2) >> 2);
}

ScopeCaptureResult AdcFast::captureScope(uint8_t timeIdx, bool falling, bool normalMode) {
  if (timeIdx > 7) timeIdx = 3;
  TimebaseSpec spec;
  memcpy_P(&spec, &TB_SPECS[timeIdx], sizeof(TimebaseSpec));

  ScopeCaptureResult res{};
  res.sampleCount = spec.nSamples;

  uint8_t mid = (uint8_t)(((uint16_t)s_prevMin + s_prevMax) >> 1);
  uint8_t span = (s_prevMax > s_prevMin) ? (uint8_t)(s_prevMax - s_prevMin) : 0;
  uint8_t hyst = (span >> 4);
  if (hyst < 3) hyst = 3;
  if (hyst > 16) hyst = 16;

  uint8_t lowTh  = (mid > hyst) ? (uint8_t)(mid - hyst) : 0;
  uint8_t highTh = (mid < (uint8_t)(255 - hyst)) ? (uint8_t)(mid + hyst) : 255;

  if (spec.realtimeTrig) {
    // 2-stage Schmitt trigger wait in free-running mode
    startFreeRun(spec.adps);
    (void)nextFreeRunSample();

    uint32_t tWaitStart = millis();
    bool armed = false;
    bool trigOk = false;

    while (true) {
      uint8_t v = nextFreeRunSample();
      if (!falling) {
        if (!armed) {
          if (v <= lowTh) armed = true;
        } else {
          if (v >= highTh) {
            trigOk = true;
            break;
          }
        }
      } else {
        if (!armed) {
          if (v >= highTh) armed = true;
        } else {
          if (v <= lowTh) {
            trigOk = true;
            break;
          }
        }
      }

      if (Buttons::anyRawPressed()) {
        res.aborted = true;
        break;
      }
      if (!normalMode && (millis() - tWaitStart) >= TRIG_TIMEOUT_MS) {
        break;
      }
    }

    if (res.aborted) {
      stopFreeRun();
      return res;
    }

    res.triggered = trigOk && (span >= 6);

    if (spec.targetUs == 0) {
      uint32_t t0 = micros();
      for (uint16_t i = 0; i < spec.nSamples; ++i) {
        g_dsp.wave[i] = nextFreeRunSample();
      }
      uint32_t t1 = micros();
      stopFreeRun();
      res.totalUs = t1 - t0;
    } else {
      stopFreeRun();
      res.totalUs = captureBurst(g_dsp.wave, spec.nSamples, spec.adps, spec.targetUs);
    }
    res.trigOffset = 0;
  } else {
    // Slow timebases (10ms, 20ms, 50ms): abortable capture + post-search trigger
    uint32_t t0 = micros();
    uint32_t nextT = t0;
    for (uint16_t i = 0; i < spec.nSamples; ++i) {
      while ((int32_t)(micros() - nextT) < 0) {
        if (Buttons::anyRawPressed()) {
          res.aborted = true;
          return res;
        }
      }
      g_dsp.wave[i] = readSingle8(spec.adps);
      nextT += spec.targetUs;
    }
    res.totalUs = micros() - t0;

    // Scan first 32 samples for a clean Schmitt crossing
    uint8_t searchMax = (uint8_t)(spec.nSamples - OLED_WIDTH);
    bool armed = false;
    res.trigOffset = 0;
    res.triggered = false;
    for (uint8_t i = 0; i < searchMax; ++i) {
      uint8_t v = g_dsp.wave[i];
      if (!falling) {
        if (!armed && v <= lowTh) armed = true;
        else if (armed && v >= highTh) {
          res.trigOffset = i;
          res.triggered = (span >= 6);
          break;
        }
      } else {
        if (!armed && v >= highTh) armed = true;
        else if (armed && v <= lowTh) {
          res.trigOffset = i;
          res.triggered = (span >= 6);
          break;
        }
      }
    }
  }

  uint8_t minV = 255, maxV = 0;
  for (uint16_t i = 0; i < spec.nSamples; ++i) {
    uint8_t v = g_dsp.wave[i];
    if (v < minV) minV = v;
    if (v > maxV) maxV = v;
  }
  res.minVal = minV;
  res.maxVal = maxV;
  res.midVal = (uint8_t)(((uint16_t)minV + maxV) >> 1);
  if ((maxV - minV) < 6) {
    res.triggered = false;
  }

  s_prevMin = minV;
  s_prevMax = maxV;
  return res;
}

void AdcFast::resetOneShot() {
  s_oneShotArmed = false;
}

bool AdcFast::pollOneShot(uint8_t timeIdx, bool falling, ScopeCaptureResult &out) {
  if (timeIdx > 7) timeIdx = 3;
  TimebaseSpec spec;
  memcpy_P(&spec, &TB_SPECS[timeIdx], sizeof(TimebaseSpec));

  if (!s_oneShotArmed) {
    // Establish resting baseline
    uint16_t sum = 0;
    for (uint8_t i = 0; i < 16; ++i) {
      sum += readSingle8(5);
    }
    s_oneShotBase = (uint8_t)(sum >> 4);
    s_oneShotArmed = true;
  }

  // Threshold: 14 ADC counts (~130 mV) away from resting baseline
  const uint8_t trigDelta = 14;
  uint8_t hi = (s_oneShotBase < (uint8_t)(255 - trigDelta)) ? (uint8_t)(s_oneShotBase + trigDelta) : 255;
  uint8_t lo = (s_oneShotBase > trigDelta) ? (uint8_t)(s_oneShotBase - trigDelta) : 0;

  startFreeRun(spec.adps < 5 ? spec.adps : 5);
  (void)nextFreeRunSample();

  uint32_t tStart = millis();
  bool fired = false;
  while ((millis() - tStart) < 40) {
    uint8_t v = nextFreeRunSample();
    if ((!falling && v >= hi) || (falling && v <= lo)) {
      fired = true;
      break;
    }
    if (Buttons::anyRawPressed()) {
      stopFreeRun();
      return false;
    }
  }

  if (!fired) {
    stopFreeRun();
    return false;
  }

  if (spec.targetUs == 0) {
    uint32_t t0 = micros();
    for (uint16_t i = 0; i < spec.nSamples; ++i) {
      g_dsp.wave[i] = nextFreeRunSample();
    }
    out.totalUs = micros() - t0;
    stopFreeRun();
  } else {
    stopFreeRun();
    out.totalUs = captureBurst(g_dsp.wave, spec.nSamples, spec.adps, spec.targetUs);
  }

  out.sampleCount = spec.nSamples;
  out.trigOffset = 0;
  out.triggered = true;
  out.aborted = false;

  uint8_t minV = 255, maxV = 0;
  for (uint16_t i = 0; i < spec.nSamples; ++i) {
    uint8_t v = g_dsp.wave[i];
    if (v < minV) minV = v;
    if (v > maxV) maxV = v;
  }
  out.minVal = minV;
  out.maxVal = maxV;
  out.midVal = (uint8_t)(((uint16_t)minV + maxV) >> 1);
  s_oneShotArmed = false;
  return true;
}
