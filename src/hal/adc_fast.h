#pragma once
#include "../config.h"
#include <stdint.h>

struct ScopeCaptureResult {
  uint8_t  trigOffset;   // Index in g_dsp.wave where the 128px viewport starts
  uint16_t sampleCount;  // Total captured samples (128..256)
  uint32_t totalUs;      // Exact elapsed microseconds for sampleCount samples
  uint8_t  minVal;
  uint8_t  maxVal;
  uint8_t  midVal;
  bool     triggered;    // True if Schmitt trigger fired (false on timeout/flat)
  bool     aborted;      // True if interrupted by button press
};

class AdcFast {
public:
  static void init(AdcRefMode refMode);
  static void setReference(AdcRefMode refMode);

  // Returns timebase label from PROGMEM, e.g. "2.0ms"
  static void getTimebaseLabel(uint8_t idx, char *outBuf, uint8_t maxLen);

  // Scope capture with Schmitt trigger + hysteresis + timeout
  static ScopeCaptureResult captureScope(uint8_t timeIdx, bool falling, bool normalMode);

  // One-shot transient check: returns true once transient triggers & captures into g_dsp.wave
  static bool pollOneShot(uint8_t timeIdx, bool falling, ScopeCaptureResult &out);
  static void resetOneShot();

  // Raw burst capture for Tuner / FFT; returns exact elapsed microseconds
  static uint32_t captureBurst(uint8_t *dst, uint16_t count, uint8_t adpsBits, uint16_t intervalUs);

  // Fast single 8-bit reading (~26 us) for high-rate edge polling
  static uint8_t readFast8();

  // Oversampled 8-bit single reading (4x average) for CV / LFO Roll mode
  static uint8_t readOversampled8();
};
