#pragma once
#include <stdint.h>

enum ButtonId : uint8_t {
  BTN_SEL  = 0,  // D8 (PB0)
  BTN_UP   = 1,  // D9 (PB1)
  BTN_DOWN = 2,  // D10 (PB2)
  BTN_HOLD = 3,  // D11 (PB3)
  BTN_COUNT = 4
};

enum ButtonEvent : uint8_t {
  EVT_NONE   = 0,
  EVT_CLICK  = 1,
  EVT_LONG   = 2,
  EVT_REPEAT = 3
};

class Buttons {
public:
  static void init();
  static void poll();

  // Returns and consumes the pending event for a button
  static ButtonEvent takeEvent(ButtonId id);

  // Instantaneous debounced state
  static bool isDown(ButtonId id);

  // Fast raw hardware check (useful for aborting slow ADC captures immediately)
  static bool anyRawPressed();

  // Timestamp of last user interaction (for HUD auto-hide)
  static uint32_t lastActivityMs();
  static void touchActivity();
};
