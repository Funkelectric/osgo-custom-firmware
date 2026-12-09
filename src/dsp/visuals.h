#pragma once
#include "../config.h"
#include <stdint.h>

constexpr uint8_t FIRE_COLS = 32;
constexpr uint8_t FIRE_ROWS = 8;

struct FireResult {
  uint8_t peakPct;   // 0..100% intensity readout
  uint8_t sparkHits; // High-frequency transient intensity
};

struct BotResult {
  uint8_t minVal;
  uint8_t maxVal;
  uint8_t spanAdc;
  int8_t  eyeX;      // -4 .. +4 px pupil offset
  int8_t  eyeY;      // -2 .. +2 px
  uint8_t blinkCnt;  // >0 when winking/blinking on kick
  uint8_t mood;      // 0=SLEEP, 1=GROOVE, 2=KICK!, 3=ACID!
};

class Visuals {
public:
  static void resetFire();
  static FireResult stepFire(uint8_t sensIdx);
  static uint8_t getFireBayerThreshold(uint8_t x, uint8_t y);

  static void resetBot();
  static BotResult stepBot(uint8_t sensIdx);
};
