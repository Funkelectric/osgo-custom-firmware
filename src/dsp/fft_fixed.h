#pragma once
#include "../config.h"
#include <stdint.h>

struct FftResult {
  uint8_t  bars[FFT_BANDS]; // 0..42 px height per band
  uint16_t peakHz;
  uint16_t nyquistHz;
  bool     hasSignal;
};

class FftFixed {
public:
  static void resetPeaks();
  static void getSpanLabel(uint8_t spanIdx, char *outBuf, uint8_t maxLen);
  static FftResult analyze(uint8_t spanIdx);
};
