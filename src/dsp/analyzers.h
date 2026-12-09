#pragma once
#include "../config.h"
#include <stdint.h>

struct ClkResult {
  uint16_t bpmX10;     // e.g. 1284 -> 128.4 BPM (0 if no pulse)
  uint16_t periodMs;   // Period in ms
  uint16_t pwMsX10;    // Pulse width in 0.1 ms
  uint8_t  dutyPct;    // 0..100 %
  bool     pulseHigh;  // Instantaneous gate state
  bool     hasSignal;
};

struct VuResult {
  uint8_t  peakBar;     // 0..108 px
  uint8_t  rmsBar;      // 0..102 px
  uint8_t  peakHoldBar; // 0..108 px
  uint8_t  spanAdc;     // Peak-to-peak ADC counts
  int16_t  dcDeltaAdc;  // Signed DC offset vs calibrated resting bias
  bool     clipped;     // True if ADC hit rail recently
};

class Analyzers {
public:
  // CLK / BPM
  static void resetClk();
  static void getClkDivLabel(uint8_t divIdx, char *outBuf, uint8_t maxLen);
  static ClkResult sampleClkWindow(uint8_t divIdx);

  // VU / DYN
  static void resetVu();
  static void clearVuClip();
  static VuResult analyzeVu();
};
