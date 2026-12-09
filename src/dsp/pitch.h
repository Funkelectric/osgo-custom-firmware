#pragma once
#include <stdint.h>

struct NoteInfo {
  char    name[4];    // e.g. "A4", "C#3", "--"
  int8_t  cents;      // -50 .. +50
  bool    valid;
};

struct TunerResult {
  float    freqHz;
  NoteInfo note;
  bool     hasSignal;
  bool     locked;
};

class Pitch {
public:
  // Fast zero-crossing estimator from an existing Scope capture buffer
  static float estimateScopeFreq(const uint8_t *buf, uint16_t count, uint32_t totalUs);

  // Convert Hz -> musical note & cents deviation (A4 = 440.0 Hz)
  static void freqToNote(float freqHz, NoteInfo &out);

  // Full AMDF + parabolic interpolation tuner acquisition & analysis
  static TunerResult analyzeTuner();
  static void resetTunerState();
};
