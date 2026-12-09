#include "buttons.h"
#include "../config.h"
#include <Arduino.h>

namespace {
struct BtnState {
  uint8_t rawLast : 1;
  uint8_t stable  : 1;
  uint8_t longFired : 1;
  uint8_t evt     : 2;  // ButtonEvent
  uint16_t debounceMs;
  uint32_t pressStartMs;
  uint32_t lastRepeatMs;
};

BtnState s_btns[BTN_COUNT];
uint32_t s_lastActivityMs = 0;

// UP and DOWN support auto-repeat on hold; SEL and HOLD support distinct short vs long press.
inline bool supportsRepeat(uint8_t id) {
  return (id == BTN_UP || id == BTN_DOWN);
}
} // namespace

void Buttons::init() {
  // Configure PB0..PB3 (D8..D11) as INPUT_PULLUP, and PD2 (D2) as INPUT_PULLUP
  DDRB &= ~0x0F;
  PORTB |= 0x0F;
  pinMode(PIN_BTN_IRQ, INPUT_PULLUP);

  uint8_t raw = (~PINB) & 0x0F;
  uint32_t now = millis();
  for (uint8_t i = 0; i < BTN_COUNT; ++i) {
    uint8_t pressed = (raw >> i) & 1;
    s_btns[i].rawLast = pressed;
    s_btns[i].stable = pressed;
    s_btns[i].longFired = 0;
    s_btns[i].evt = EVT_NONE;
    s_btns[i].debounceMs = (uint16_t)now;
    s_btns[i].pressStartMs = now;
    s_btns[i].lastRepeatMs = now;
  }
  s_lastActivityMs = now;
}

void Buttons::poll() {
  uint32_t now = millis();
  uint8_t rawBits = (~PINB) & 0x0F; // Active LOW -> 1 when pressed

  for (uint8_t i = 0; i < BTN_COUNT; ++i) {
    BtnState &b = s_btns[i];
    uint8_t raw = (rawBits >> i) & 1;

    if (raw != b.rawLast) {
      b.rawLast = raw;
      b.debounceMs = (uint16_t)now;
    }

    if ((uint16_t)((uint16_t)now - b.debounceMs) >= BTN_DEBOUNCE_MS) {
      if (raw != b.stable) {
        b.stable = raw;
        s_lastActivityMs = now;
        if (raw) {
          // Pressed
          b.pressStartMs = now;
          b.lastRepeatMs = now;
          b.longFired = 0;
          if (supportsRepeat(i)) {
            b.evt = EVT_CLICK;
          }
        } else {
          // Released
          if (!supportsRepeat(i) && !b.longFired) {
            b.evt = EVT_CLICK;
          }
          b.longFired = 0;
        }
      } else if (b.stable) {
        // Held down
        uint32_t held = now - b.pressStartMs;
        if (supportsRepeat(i)) {
          if (held >= BTN_REPEAT_DELAY_MS &&
              (now - b.lastRepeatMs) >= BTN_REPEAT_RATE_MS) {
            b.lastRepeatMs = now;
            b.evt = EVT_REPEAT;
            s_lastActivityMs = now;
          }
        } else {
          if (!b.longFired && held >= BTN_LONG_PRESS_MS) {
            b.longFired = 1;
            b.evt = EVT_LONG;
            s_lastActivityMs = now;
          }
        }
      }
    }
  }
}

ButtonEvent Buttons::takeEvent(ButtonId id) {
  ButtonEvent e = (ButtonEvent)s_btns[id].evt;
  s_btns[id].evt = EVT_NONE;
  return e;
}

bool Buttons::isDown(ButtonId id) {
  return s_btns[id].stable != 0;
}

bool Buttons::anyRawPressed() {
  return ((~PINB) & 0x0F) != 0;
}

uint32_t Buttons::lastActivityMs() {
  return s_lastActivityMs;
}

void Buttons::touchActivity() {
  s_lastActivityMs = millis();
}
