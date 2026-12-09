#pragma once
#include "../config.h"
#include "../dsp/analyzers.h"
#include "../dsp/fft_fixed.h"
#include "../dsp/pitch.h"
#include "../dsp/visuals.h"
#include "../hal/adc_fast.h"
#include <stdint.h>

class Screens {
public:
  static void renderBootSplash();
  static void renderModeSplash(AppMode mode);

  static void renderScope(const ScopeCaptureResult &cap,
                          float freqHz,
                          bool held,
                          bool oneShotArmed,
                          bool showHud);

  static void renderTuner(const TunerResult &res, bool held);

  static void renderFft(const FftResult &res, uint8_t spanIdx, bool held, bool showHud);

  static void renderRoll(uint8_t validSamples,
                         uint8_t rollTimeIdx,
                         uint32_t elapsedSec,
                         bool held,
                         bool showHud);

  static void renderClk(const ClkResult &res, uint8_t divIdx, bool held, bool showHud);

  static void renderVu(const VuResult &res, bool held, bool showHud);

  static void renderFire(const FireResult &res, uint8_t sensIdx, bool held, bool showHud);

  static void renderBot(const BotResult &res, bool held);

  static void renderQuickMenu(uint8_t selectedIdx, uint8_t scrollTop);

  static void renderSettings(uint8_t selectedIdx, uint8_t scrollTop);

  static void getRollLabel(uint8_t idx, char *outBuf, uint8_t maxLen);
  static uint16_t getRollSampleMs(uint8_t idx);
};
