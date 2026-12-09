#include "config.h"
#include "dsp/analyzers.h"
#include "dsp/fft_fixed.h"
#include "dsp/pitch.h"
#include "dsp/visuals.h"
#include "hal/adc_fast.h"
#include "hal/buttons.h"
#include "hal/storage.h"
#include "ui/display.h"
#include "ui/screens.h"
#include <Arduino.h>

SharedDspBuffer g_dsp;
uint8_t g_aux32[FFT_BANDS];
AppSettings g_cfg;

namespace {
constexpr uint8_t MENU_TOTAL_ITEMS   = 9;
constexpr uint8_t SETTINGS_ITEMS     = 8;
constexpr uint8_t LIST_VISIBLE_ROWS  = 5;

AppMode s_uiState = MODE_SCOPE;
AppMode s_prevLiveMode = MODE_SCOPE;

bool s_held = false;
bool s_oneShotArmed = false;

uint8_t s_menuIdx = 0;
uint8_t s_menuScroll = 0;
uint8_t s_settingsIdx = 0;
uint8_t s_settingsScroll = 0;

// Shared per-mode result cache (reduces static SRAM across mutually exclusive modes)
union ModeCache {
  struct {
    ScopeCaptureResult cap;
    float freq;
  } scope;
  TunerResult tuner;
  FftResult   fft;
  ClkResult   clk;
  VuResult    vu;
  FireResult  fire;
  BotResult   bot;
} s_cache;

// CV Roll state
uint8_t  s_rollValid = 0;
uint32_t s_rollLastSampleMs = 0;
uint32_t s_rollStartMs = 0;

bool isHudVisible() {
  if (g_cfg.hudMode == HUD_ALWAYS) return true;
  if (g_cfg.hudMode == HUD_OFF)    return false;
  return (millis() - Buttons::lastActivityMs()) < HUD_AUTOHIDE_MS;
}

void updateListNavigation(uint8_t &idx, uint8_t &scroll, uint8_t totalItems, ButtonEvent eUp, ButtonEvent eDown) {
  if (eUp == EVT_CLICK || eUp == EVT_REPEAT) {
    idx = (idx == 0) ? (uint8_t)(totalItems - 1) : (uint8_t)(idx - 1);
  }
  if (eDown == EVT_CLICK || eDown == EVT_REPEAT) {
    idx = (uint8_t)((idx + 1) % totalItems);
  }
  if (idx < scroll) {
    scroll = idx;
  } else if (idx >= scroll + LIST_VISIBLE_ROWS) {
    scroll = (uint8_t)(idx - LIST_VISIBLE_ROWS + 1);
  }
}

void enterLiveMode(AppMode m) {
  if (m > MODE_BOT) m = MODE_SCOPE;
  g_cfg.mode = (uint8_t)m;
  s_prevLiveMode = m;
  s_uiState = m;
  s_held = false;
  s_oneShotArmed = false;
  Buttons::touchActivity();

  if (m == MODE_SCOPE) {
    s_cache.scope.cap = ScopeCaptureResult{};
    s_cache.scope.freq = 0.0f;
  } else if (m == MODE_TUNER) {
    Pitch::resetTunerState();
    s_cache.tuner = TunerResult{};
  } else if (m == MODE_FFT) {
    FftFixed::resetPeaks();
    s_cache.fft = FftResult{};
  } else if (m == MODE_ROLL) {
    uint8_t v = AdcFast::readOversampled8();
    for (uint8_t i = 0; i < OLED_WIDTH; ++i) g_dsp.wave[i] = v;
    s_rollValid = 1;
    s_rollLastSampleMs = millis();
    s_rollStartMs = millis();
  } else if (m == MODE_CLK) {
    Analyzers::resetClk();
    s_cache.clk = ClkResult{};
  } else if (m == MODE_VU) {
    Analyzers::resetVu();
    s_cache.vu = VuResult{};
  } else if (m == MODE_FIRE) {
    Visuals::resetFire();
    s_cache.fire = FireResult{};
  } else if (m == MODE_BOT) {
    Visuals::resetBot();
    s_cache.bot = BotResult{};
  }
}

void handleMenuButtons() {
  ButtonEvent eUp   = Buttons::takeEvent(BTN_UP);
  ButtonEvent eDown = Buttons::takeEvent(BTN_DOWN);
  ButtonEvent eSel  = Buttons::takeEvent(BTN_SEL);
  ButtonEvent eHold = Buttons::takeEvent(BTN_HOLD);

  updateListNavigation(s_menuIdx, s_menuScroll, MENU_TOTAL_ITEMS, eUp, eDown);

  if (eSel == EVT_CLICK) {
    if (s_menuIdx < 8) {
      AppMode target = (AppMode)s_menuIdx;
      Screens::renderModeSplash(target);
      uint32_t t0 = millis();
      while ((millis() - t0) < 1500UL) {
        if ((millis() - t0) > 220UL && Buttons::anyRawPressed()) {
          while (Buttons::anyRawPressed()) {
            delay(15);
          }
          Buttons::init();
          break;
        }
        delay(15);
      }
      enterLiveMode(target);
      Storage::markDirty();
    } else {
      s_settingsIdx = 0;
      s_settingsScroll = 0;
      s_uiState = MODE_SETTINGS;
    }
  } else if (eSel == EVT_LONG || eHold == EVT_CLICK) {
    s_uiState = s_prevLiveMode;
    Buttons::touchActivity();
  }
}

void applySettingsItem(uint8_t idx) {
  switch (idx) {
    case 0:
      g_cfg.hudMode = (uint8_t)((g_cfg.hudMode + 1) % 3);
      break;
    case 1:
      g_cfg.trigFalling = g_cfg.trigFalling ? 0 : 1;
      break;
    case 2:
      g_cfg.trigMode = (g_cfg.trigMode == TRIG_AUTO) ? TRIG_NORMAL : TRIG_AUTO;
      break;
    case 3:
      g_cfg.oledType = (g_cfg.oledType == OLED_SSD1306) ? OLED_SH1106 : OLED_SSD1306;
      g_display.setType((OledDriverType)g_cfg.oledType);
      break;
    case 4:
      g_cfg.adcRef = (g_cfg.adcRef == ADC_REF_1V1) ? ADC_REF_5V0 : ADC_REF_1V1;
      AdcFast::setReference((AdcRefMode)g_cfg.adcRef);
      break;
    case 5:
      g_cfg.flipScreen = g_cfg.flipScreen ? 0 : 1;
      g_display.setFlip(g_cfg.flipScreen != 0);
      break;
    case 6: {
      uint8_t v = AdcFast::readOversampled8();
      int16_t nom = (g_cfg.adcRef == ADC_REF_1V1) ? 95 : 21;
      int16_t diff = (int16_t)v - nom;
      if (diff < -32) diff = -32;
      if (diff > 32)  diff = 32;
      g_cfg.zeroOffset = (int8_t)diff;
      break;
    }
    case 7:
    default:
      Storage::saveNow(g_cfg);
      s_uiState = MODE_MENU;
      return;
  }
  Storage::markDirty();
}

void handleSettingsButtons() {
  ButtonEvent eUp   = Buttons::takeEvent(BTN_UP);
  ButtonEvent eDown = Buttons::takeEvent(BTN_DOWN);
  ButtonEvent eSel  = Buttons::takeEvent(BTN_SEL);
  ButtonEvent eHold = Buttons::takeEvent(BTN_HOLD);

  updateListNavigation(s_settingsIdx, s_settingsScroll, SETTINGS_ITEMS, eUp, eDown);

  if (eSel == EVT_CLICK) {
    applySettingsItem(s_settingsIdx);
  } else if (eSel == EVT_LONG) {
    Storage::saveNow(g_cfg);
    s_uiState = s_prevLiveMode;
    Buttons::touchActivity();
  } else if (eHold == EVT_CLICK) {
    Storage::saveNow(g_cfg);
    s_uiState = MODE_MENU;
  }
}

void handleLiveButtons() {
  ButtonEvent eSel  = Buttons::takeEvent(BTN_SEL);
  ButtonEvent eUp   = Buttons::takeEvent(BTN_UP);
  ButtonEvent eDown = Buttons::takeEvent(BTN_DOWN);
  ButtonEvent eHold = Buttons::takeEvent(BTN_HOLD);

  if (eSel == EVT_CLICK) {
    s_menuIdx = (uint8_t)s_prevLiveMode;
    s_menuScroll = (s_menuIdx >= LIST_VISIBLE_ROWS)
                     ? (uint8_t)(s_menuIdx - LIST_VISIBLE_ROWS + 1)
                     : 0;
    s_uiState = MODE_MENU;
    return;
  }
  if (eSel == EVT_LONG) {
    g_cfg.hudMode = (uint8_t)((g_cfg.hudMode + 1) % 3);
    Storage::markDirty();
    Buttons::touchActivity();
  }

  if (eHold == EVT_CLICK) {
    if (s_oneShotArmed) {
      s_oneShotArmed = false;
      s_held = false;
    } else {
      s_held = !s_held;
      if (s_uiState == MODE_VU && !s_held) {
        Analyzers::clearVuClip();
      }
    }
    Buttons::touchActivity();
  } else if (eHold == EVT_LONG && s_uiState == MODE_SCOPE) {
    s_held = false;
    s_oneShotArmed = true;
    AdcFast::resetOneShot();
    Buttons::touchActivity();
  }

  bool up = (eUp == EVT_CLICK || eUp == EVT_REPEAT);
  bool dn = (eDown == EVT_CLICK || eDown == EVT_REPEAT);

  if (up || dn) {
    if (s_uiState == MODE_SCOPE) {
      if (up && g_cfg.scopeTimeIdx > 0) g_cfg.scopeTimeIdx--;
      if (dn && g_cfg.scopeTimeIdx < 7) g_cfg.scopeTimeIdx++;
      Storage::markDirty();
    } else if (s_uiState == MODE_FFT) {
      if (up && g_cfg.fftSpanIdx > 0) g_cfg.fftSpanIdx--;
      if (dn && g_cfg.fftSpanIdx < 2) g_cfg.fftSpanIdx++;
      FftFixed::resetPeaks();
      Storage::markDirty();
    } else if (s_uiState == MODE_ROLL) {
      if (up && g_cfg.rollTimeIdx > 0) g_cfg.rollTimeIdx--;
      if (dn && g_cfg.rollTimeIdx < 5) g_cfg.rollTimeIdx++;
      Storage::markDirty();
    } else if (s_uiState == MODE_CLK) {
      if (up && g_cfg.clkDivIdx > 0) g_cfg.clkDivIdx--;
      if (dn && g_cfg.clkDivIdx < 3) g_cfg.clkDivIdx++;
      Storage::markDirty();
    } else if (s_uiState == MODE_VU) {
      g_cfg.adcRef = (g_cfg.adcRef == ADC_REF_1V1) ? ADC_REF_5V0 : ADC_REF_1V1;
      AdcFast::setReference((AdcRefMode)g_cfg.adcRef);
      Analyzers::resetVu();
      Storage::markDirty();
    } else if (s_uiState == MODE_FIRE || s_uiState == MODE_BOT) {
      if (up && g_cfg.visSensIdx > 0) g_cfg.visSensIdx--;
      if (dn && g_cfg.visSensIdx < 2) g_cfg.visSensIdx++;
      Storage::markDirty();
    }
    Buttons::touchActivity();
  }
}
} // namespace

void setup() {
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);

  Buttons::init();
  Storage::load(g_cfg);
  AdcFast::init((AdcRefMode)g_cfg.adcRef);

  g_display.begin();
  g_display.setType((OledDriverType)g_cfg.oledType);
  g_display.setFlip(g_cfg.flipScreen != 0);

  Screens::renderBootSplash();
  delay(4000);

  enterLiveMode((AppMode)g_cfg.mode);
}

void loop() {
  Buttons::poll();
  Storage::service(g_cfg);

  if (s_uiState == MODE_MENU) {
    handleMenuButtons();
    if (s_uiState == MODE_MENU) {
      Screens::renderQuickMenu(s_menuIdx, s_menuScroll);
      delay(20);
    }
    return;
  }

  if (s_uiState == MODE_SETTINGS) {
    handleSettingsButtons();
    if (s_uiState == MODE_SETTINGS) {
      Screens::renderSettings(s_settingsIdx, s_settingsScroll);
      delay(20);
    }
    return;
  }

  handleLiveButtons();
  if (s_uiState != s_prevLiveMode) return;

  bool hud = isHudVisible();

  switch (s_uiState) {
    case MODE_SCOPE: {
      if (s_oneShotArmed) {
        ScopeCaptureResult cap{};
        if (AdcFast::pollOneShot(g_cfg.scopeTimeIdx, g_cfg.trigFalling != 0, cap)) {
          s_cache.scope.cap = cap;
          s_cache.scope.freq = Pitch::estimateScopeFreq(g_dsp.wave, cap.sampleCount, cap.totalUs);
          s_oneShotArmed = false;
          s_held = true;
          digitalWrite(PIN_LED, HIGH);
        }
      } else if (!s_held) {
        digitalWrite(PIN_LED, HIGH);
        ScopeCaptureResult cap = AdcFast::captureScope(
            g_cfg.scopeTimeIdx,
            g_cfg.trigFalling != 0,
            g_cfg.trigMode == TRIG_NORMAL);
        digitalWrite(PIN_LED, LOW);
        if (!cap.aborted) {
          s_cache.scope.cap = cap;
          s_cache.scope.freq = Pitch::estimateScopeFreq(g_dsp.wave, cap.sampleCount, cap.totalUs);
        }
      } else {
        digitalWrite(PIN_LED, LOW);
      }
      Screens::renderScope(s_cache.scope.cap, s_cache.scope.freq, s_held, s_oneShotArmed, hud);
      break;
    }

    case MODE_TUNER: {
      if (!s_held) {
        TunerResult tr = Pitch::analyzeTuner();
        if (!Buttons::anyRawPressed()) {
          s_cache.tuner = tr;
        }
      }
      digitalWrite(PIN_LED, s_cache.tuner.locked ? HIGH : LOW);
      Screens::renderTuner(s_cache.tuner, s_held);
      break;
    }

    case MODE_FFT: {
      if (!s_held) {
        FftResult fr = FftFixed::analyze(g_cfg.fftSpanIdx);
        if (!Buttons::anyRawPressed()) {
          s_cache.fft = fr;
        }
      }
      Screens::renderFft(s_cache.fft, g_cfg.fftSpanIdx, s_held, hud);
      break;
    }

    case MODE_ROLL: {
      uint32_t now = millis();
      uint16_t stepMs = Screens::getRollSampleMs(g_cfg.rollTimeIdx);
      if (!s_held && (now - s_rollLastSampleMs) >= stepMs) {
        s_rollLastSampleMs = now;
        for (uint8_t i = 0; i < OLED_WIDTH - 1; ++i) {
          g_dsp.wave[i] = g_dsp.wave[i + 1];
        }
        g_dsp.wave[OLED_WIDTH - 1] = AdcFast::readOversampled8();
        if (s_rollValid < OLED_WIDTH) s_rollValid++;
      }
      uint32_t elapsedSec = (now - s_rollStartMs) / 1000UL;
      Screens::renderRoll(s_rollValid, g_cfg.rollTimeIdx, elapsedSec, s_held, hud);
      break;
    }

    case MODE_CLK: {
      if (!s_held) {
        ClkResult cr = Analyzers::sampleClkWindow(g_cfg.clkDivIdx);
        if (!Buttons::anyRawPressed()) {
          s_cache.clk = cr;
        }
      }
      digitalWrite(PIN_LED, s_cache.clk.pulseHigh ? HIGH : LOW);
      Screens::renderClk(s_cache.clk, g_cfg.clkDivIdx, s_held, hud);
      break;
    }

    case MODE_VU: {
      if (!s_held) {
        VuResult vr = Analyzers::analyzeVu();
        if (!Buttons::anyRawPressed()) {
          s_cache.vu = vr;
        }
      }
      digitalWrite(PIN_LED, s_cache.vu.clipped ? HIGH : LOW);
      Screens::renderVu(s_cache.vu, s_held, hud);
      break;
    }

    case MODE_FIRE: {
      if (!s_held) {
        s_cache.fire = Visuals::stepFire(g_cfg.visSensIdx);
      }
      digitalWrite(PIN_LED, (s_cache.fire.peakPct > 60) ? HIGH : LOW);
      Screens::renderFire(s_cache.fire, g_cfg.visSensIdx, s_held, hud);
      break;
    }

    case MODE_BOT: {
      if (!s_held) {
        BotResult br = Visuals::stepBot(g_cfg.visSensIdx);
        if (!Buttons::anyRawPressed()) {
          s_cache.bot = br;
        }
      }
      digitalWrite(PIN_LED, (s_cache.bot.blinkCnt > 0) ? HIGH : LOW);
      Screens::renderBot(s_cache.bot, s_held);
      break;
    }

    default:
      enterLiveMode(MODE_SCOPE);
      break;
  }
}
