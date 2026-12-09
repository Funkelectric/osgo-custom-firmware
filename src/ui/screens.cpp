#include "screens.h"
#include "../build_info.h"
#include "display.h"
#include "sarmiento_logo.h"
#include "widgets.h"
#include <avr/pgmspace.h>
#include <string.h>

namespace {
// Dual-color 128x64 OLED hardware zones:
//   y =  0..15 : Yellow header band (keep all header pills within y = 0..13)
//   y = 16..63 : Blue main viewport (keep all waveforms, bars, big notes, menu rows >= y=17)
constexpr uint8_t BLUE_TOP = 17;

const char STR_OSGO[]      PROGMEM = "OSGO";
const char STR_SUBTITLE[]  PROGMEM = "AUDIO BAZAR";
const char STR_FW_VER[]    PROGMEM = FW_VERSION_STR;
const char STR_FW_DATE[]   PROGMEM = FW_BUILD_DATE;
const char STR_SCOPE[]     PROGMEM = "SCOPE";
const char STR_TUNER[]     PROGMEM = "TUNER";
const char STR_FFT[]       PROGMEM = "FFT";
const char STR_CV_ROLL[]   PROGMEM = "CV ROLL";
const char STR_CLK_BPM[]   PROGMEM = "CLK/BPM";
const char STR_VU_DYN[]    PROGMEM = "VU/DYN";
const char STR_FIRE[]      PROGMEM = "FIRE";
const char STR_BASS_BOT[]  PROGMEM = "BASS BOT";
const char STR_SEL_MODE[]  PROGMEM = "SELECT MODE";
const char STR_SETTINGS[]  PROGMEM = "SETTINGS";
const char STR_HOLD[]      PROGMEM = "HOLD";
const char STR_ARM[]       PROGMEM = "ARM";
const char STR_TRIG[]      PROGMEM = "TRIG";
const char STR_PULSE[]     PROGMEM = "PULSE";
const char STR_BARS[]      PROGMEM = "BARS";
const char STR_LOCKED[]    PROGMEM = "LOCKED";
const char STR_IN[]        PROGMEM = "IN";
const char STR_CLIP[]      PROGMEM = "CLIP!";
const char STR_OK[]        PROGMEM = "OK";

const char MENU_0[] PROGMEM = "AUDIO SCOPE";
const char MENU_1[] PROGMEM = "CHROMATIC TUNER";
const char MENU_2[] PROGMEM = "FFT SPECTRUM";
const char MENU_3[] PROGMEM = "CV ROLL";
const char MENU_4[] PROGMEM = "CLK / BPM";
const char MENU_5[] PROGMEM = "VU / DYN METER";
const char MENU_6[] PROGMEM = "BAYER FIRE";
const char MENU_7[] PROGMEM = "BASS BOT";
const char MENU_8[] PROGMEM = "SETTINGS";

const char *const MENU_ITEMS[9] PROGMEM = {
  MENU_0, MENU_1, MENU_2, MENU_3, MENU_4, MENU_5, MENU_6, MENU_7, MENU_8
};

const char ROLL_0[] PROGMEM = "50ms/d";
const char ROLL_1[] PROGMEM = "0.1s/d";
const char ROLL_2[] PROGMEM = "0.2s/d";
const char ROLL_3[] PROGMEM = "0.5s/d";
const char ROLL_4[] PROGMEM = "1.0s/d";
const char ROLL_5[] PROGMEM = "2.0s/d";

const char *const ROLL_LABELS[6] PROGMEM = {
  ROLL_0, ROLL_1, ROLL_2, ROLL_3, ROLL_4, ROLL_5
};

const uint16_t ROLL_SAMPLE_MS[6] PROGMEM = { 2, 3, 6, 16, 31, 62 };

char *appendULong(char *dst, uint32_t v) {
  char tmp[11];
  uint8_t n = 0;
  do {
    tmp[n++] = (char)('0' + (v % 10UL));
    v /= 10UL;
  } while (v > 0);
  while (n > 0) *dst++ = tmp[--n];
  *dst = '\0';
  return dst;
}

char *appendTwoDigits(char *dst, uint16_t v) {
  *dst++ = (char)('0' + ((v / 10) % 10));
  *dst++ = (char)('0' + (v % 10));
  *dst = '\0';
  return dst;
}

char *appendSigned(char *dst, int16_t v, bool alwaysPlus) {
  if (v < 0) {
    *dst++ = '-';
    v = -v;
  } else if (alwaysPlus) {
    *dst++ = '+';
  }
  return appendULong(dst, (uint16_t)v);
}

void formatTenths(uint16_t tenths, char *out) {
  char *p = appendULong(out, tenths / 10U);
  *p++ = '.';
  *p++ = (char)('0' + (tenths % 10U));
  *p = '\0';
}

void formatVoltsTenths(int16_t tenths, char *out, bool showPlus) {
  uint8_t pos = 0;
  if (tenths < 0) {
    out[pos++] = '-';
    tenths = -tenths;
  } else if (showPlus && tenths > 0) {
    out[pos++] = '+';
  }
  int16_t whole = tenths / 10;
  int16_t frac  = tenths % 10;
  if (whole >= 10) out[pos++] = (char)('0' + (whole / 10));
  out[pos++] = (char)('0' + (whole % 10));
  out[pos++] = '.';
  out[pos++] = (char)('0' + frac);
  out[pos++] = 'V';
  out[pos] = '\0';
}

// Convert ADC8 delta to millivolts * 100
int32_t adcDeltaToMvX100(int16_t delta) {
  uint32_t mvPerStepX100 = (g_cfg.adcRef == ADC_REF_1V1)
                             ? MV_PER_STEP_1V1_X100
                             : MV_PER_STEP_5V0_X100;
  return (int32_t)delta * (int32_t)mvPerStepX100;
}

int16_t adcDeltaToTenthsV(int16_t delta) {
  int32_t mvX100 = adcDeltaToMvX100(delta);
  if (mvX100 >= 0) return (int16_t)((mvX100 + 5000L) / 10000L);
  return (int16_t)((mvX100 - 5000L) / 10000L);
}

void formatFreqShort(float hz, char *out) {
  if (hz < 1.0f) {
    strcpy_P(out, PSTR("--- Hz"));
    return;
  }
  if (hz < 1000.0f) {
    char *p = appendULong(out, (uint16_t)(hz + 0.5f));
    strcpy_P(p, PSTR("Hz"));
  } else {
    uint16_t tenthsK = (uint16_t)((hz / 100.0f) + 0.5f);
    char *p = appendULong(out, tenthsK / 10);
    *p++ = '.';
    *p++ = (char)('0' + (tenthsK % 10));
    *p++ = 'k';
    *p = '\0';
  }
}

void drawMenuRow(uint8_t rowIdx, const char *label, bool fromProgmem, bool selected) {
  int16_t y = 17 + (int16_t)rowIdx * 9;
  if (selected) {
    g_display.fillRoundRect(0, y, 121, 9, COL_WHITE);
    Widgets::drawDot(4, y + 3, true, COL_BLACK);
    if (fromProgmem) Widgets::drawText5x7_P(10, y + 1, label, COL_BLACK);
    else             Widgets::drawText5x7(10, y + 1, label, COL_BLACK);
  } else {
    if (fromProgmem) Widgets::drawText5x7_P(10, y + 1, label, COL_WHITE);
    else             Widgets::drawText5x7(10, y + 1, label, COL_WHITE);
  }
}

void drawMenuScrollbar(uint8_t selectedIdx, uint8_t totalItems) {
  g_display.drawVLine(125, 17, 45, COL_WHITE);
  int16_t thumbY = 17 + ((int16_t)selectedIdx * 34) / (totalItems - 1);
  g_display.fillRect(124, thumbY, 3, 11, COL_WHITE);
}
void drawModeIcon(AppMode mode, int16_t x, int16_t y) {
  // 28x28 rounded badge on left of splash card
  g_display.drawRoundRect(x, y, 28, 28, COL_WHITE);
  switch (mode) {
    case MODE_SCOPE:
      g_display.drawDottedHLine(x + 3, y + 14, 22, 3);
      g_display.drawLine(x + 3, y + 14, x + 8, y + 6, COL_WHITE);
      g_display.drawLine(x + 8, y + 6, x + 15, y + 22, COL_WHITE);
      g_display.drawLine(x + 15, y + 22, x + 21, y + 8, COL_WHITE);
      g_display.drawLine(x + 21, y + 8, x + 25, y + 14, COL_WHITE);
      break;
    case MODE_TUNER:
      g_display.drawHLine(x + 4, y + 15, 20, COL_WHITE);
      g_display.drawVLine(x + 7, y + 13, 5, COL_WHITE);
      g_display.drawVLine(x + 20, y + 13, 5, COL_WHITE);
      g_display.fillRoundRect(x + 12, y + 7, 4, 15, COL_WHITE);
      break;
    case MODE_FFT:
      g_display.fillRect(x + 4, y + 17, 3, 7, COL_WHITE);
      g_display.fillRect(x + 8, y + 10, 3, 14, COL_WHITE);
      g_display.fillRect(x + 12, y + 6, 3, 18, COL_WHITE);
      g_display.fillRect(x + 16, y + 13, 3, 11, COL_WHITE);
      g_display.fillRect(x + 20, y + 19, 3, 5, COL_WHITE);
      g_display.drawHLine(x + 12, y + 4, 3, COL_WHITE);
      break;
    case MODE_ROLL:
      g_display.drawDottedHLine(x + 3, y + 14, 22, 3);
      g_display.drawLine(x + 3, y + 19, x + 10, y + 9, COL_WHITE);
      g_display.drawLine(x + 10, y + 9, x + 18, y + 20, COL_WHITE);
      g_display.drawLine(x + 18, y + 20, x + 24, y + 12, COL_WHITE);
      g_display.drawHLine(x + 6, y + 5, 14, COL_WHITE);
      g_display.drawLine(x + 6, y + 5, x + 9, y + 3, COL_WHITE);
      break;
    case MODE_CLK:
      g_display.drawHLine(x + 3, y + 20, 5, COL_WHITE);
      g_display.drawVLine(x + 8, y + 8, 13, COL_WHITE);
      g_display.drawHLine(x + 8, y + 8, 6, COL_WHITE);
      g_display.drawVLine(x + 14, y + 8, 13, COL_WHITE);
      g_display.drawHLine(x + 14, y + 20, 5, COL_WHITE);
      g_display.drawVLine(x + 19, y + 8, 13, COL_WHITE);
      g_display.drawHLine(x + 19, y + 8, 5, COL_WHITE);
      break;
    case MODE_VU:
      g_display.drawRoundRect(x + 4, y + 7, 20, 6, COL_WHITE);
      g_display.fillRect(x + 6, y + 9, 13, 2, COL_WHITE);
      g_display.drawRoundRect(x + 4, y + 15, 20, 6, COL_WHITE);
      g_display.fillRect(x + 6, y + 17, 9, 2, COL_WHITE);
      break;
    case MODE_FIRE:
      g_display.fillRect(x + 6, y + 18, 16, 6, COL_WHITE);
      g_display.fillRect(x + 8, y + 13, 12, 5, COL_WHITE);
      g_display.fillRect(x + 10, y + 9, 4, 4, COL_WHITE);
      g_display.fillRect(x + 15, y + 10, 3, 3, COL_WHITE);
      g_display.setPixel(x + 11, y + 6, COL_WHITE);
      g_display.setPixel(x + 17, y + 7, COL_WHITE);
      break;
    case MODE_BOT:
    default:
      g_display.drawRoundRect(x + 5, y + 6, 7, 6, COL_WHITE);
      g_display.fillRect(x + 8, y + 8, 2, 2, COL_WHITE);
      g_display.drawRoundRect(x + 16, y + 6, 7, 6, COL_WHITE);
      g_display.fillRect(x + 19, y + 8, 2, 2, COL_WHITE);
      g_display.drawRoundRect(x + 5, y + 15, 18, 7, COL_WHITE);
      g_display.drawHLine(x + 8, y + 18, 12, COL_WHITE);
      break;
  }
}

const char MS_T0[] PROGMEM = "AUDIO SCOPE";
const char MS_T1[] PROGMEM = "CHROMA TUNER";
const char MS_T2[] PROGMEM = "FFT SPECTRUM";
const char MS_T3[] PROGMEM = "CV / LFO ROLL";
const char MS_T4[] PROGMEM = "CLK / BPM";
const char MS_T5[] PROGMEM = "VU / DYN";
const char MS_T6[] PROGMEM = "BAYER FIRE";
const char MS_T7[] PROGMEM = "BASS BOT";

const char MS_S0[] PROGMEM = "SCHMITT TRIG";
const char MS_S1[] PROGMEM = "AMDF PITCH";
const char MS_S2[] PROGMEM = "128-PT RADIX2";
const char MS_S3[] PROGMEM = "4x OVERSAMPLE";
const char MS_S4[] PROGMEM = "250us PULSE";
const char MS_S5[] PROGMEM = "PK + RMS dB";
const char MS_S6[] PROGMEM = "4x4 DITHER";
const char MS_S7[] PROGMEM = "CV EYES+WAVE";

const char MS_H0[] PROGMEM = "^/v TIMEBASE";
const char MS_H1[] PROGMEM = "LOCK <= +-5c";
const char MS_H2[] PROGMEM = "^/v 5-20kHz";
const char MS_H3[] PROGMEM = "^/v 50ms-2s";
const char MS_H4[] PROGMEM = "^/v DIVIDER";
const char MS_H5[] PROGMEM = "^/v 1.1/5.0V";
const char MS_H6[] PROGMEM = "^/v 1x-4x";
const char MS_H7[] PROGMEM = "^/v SENS";

const char *const MS_TITLES[8] PROGMEM = { MS_T0, MS_T1, MS_T2, MS_T3, MS_T4, MS_T5, MS_T6, MS_T7 };
const char *const MS_SUBS[8]   PROGMEM = { MS_S0, MS_S1, MS_S2, MS_S3, MS_S4, MS_S5, MS_S6, MS_S7 };
const char *const MS_HINTS[8]  PROGMEM = { MS_H0, MS_H1, MS_H2, MS_H3, MS_H4, MS_H5, MS_H6, MS_H7 };
} // namespace

void Screens::getRollLabel(uint8_t idx, char *outBuf, uint8_t maxLen) {
  if (idx > 5) idx = 3;
  const char *ptr = (const char *)pgm_read_ptr(&ROLL_LABELS[idx]);
  strncpy_P(outBuf, ptr, maxLen - 1);
  outBuf[maxLen - 1] = '\0';
}

uint16_t Screens::getRollSampleMs(uint8_t idx) {
  if (idx > 5) idx = 3;
  return pgm_read_word(&ROLL_SAMPLE_MS[idx]);
}

void Screens::renderBootSplash() {
  g_display.clear();

  // 1. Yellow header zone (y = 2..12): centered OSGO pill with flanking faceplate dashes
  int16_t pw = Widgets::textWidth5x7_P(STR_OSGO) + 8;
  int16_t px = (OLED_WIDTH - pw) >> 1;
  g_display.fillRoundRect(px, 2, pw, 11, COL_WHITE);
  Widgets::drawText5x7_P(px + 4, 4, STR_OSGO, COL_BLACK);
  for (int16_t dx = 28; dx < px - 4; dx += 4) {
    g_display.drawHLine(dx, 7, 2, COL_WHITE);
  }
  for (int16_t dx = px + pw + 4; dx < 98; dx += 4) {
    g_display.drawHLine(dx, 7, 2, COL_WHITE);
  }

  // 2. Blue upper zone (y = 16..36): Sarmiento wordmark bitmap (96x21)
  const uint8_t logoX = (OLED_WIDTH - SARMIENTO_LOGO_W) >> 1;
  const uint8_t logoY = 16;
  const uint8_t bpr = SARMIENTO_LOGO_W >> 3;
  for (uint8_t row = 0; row < SARMIENTO_LOGO_H; ++row) {
    for (uint8_t bx = 0; bx < bpr; ++bx) {
      uint8_t byteVal = pgm_read_byte(&SARMIENTO_LOGO_BITMAP[(uint16_t)row * bpr + bx]);
      if (byteVal == 0) continue;
      for (uint8_t bit = 0; bit < 8; ++bit) {
        if (byteVal & (1U << (7 - bit))) {
          g_display.setPixel(logoX + (bx << 3) + bit, logoY + row, COL_WHITE);
        }
      }
    }
  }

  // 3. Blue mid zone (y = 40..46): "AUDIO BAZAR" with flanking rules
  int16_t sw = Widgets::textWidth5x7_P(STR_SUBTITLE);
  int16_t sx = (OLED_WIDTH - sw) >> 1;
  Widgets::drawText5x7_P(sx, 40, STR_SUBTITLE, COL_WHITE);
  if (sx > 20) {
    g_display.drawHLine(16, 43, sx - 20, COL_WHITE);
    g_display.drawHLine(sx + sw + 4, 43, 112 - (sx + sw + 4), COL_WHITE);
  }

  // 4. Dotted divider + dynamic version & DD/MM/YYYY build date (y = 50..60)
  g_display.drawDottedHLine(16, 50, 97, 3);

  int16_t vw = Widgets::textWidth5x7_P(STR_FW_VER);
  int16_t dw = Widgets::textWidth5x7_P(STR_FW_DATE);
  int16_t totalW = vw + 10 + dw;
  int16_t vx = (OLED_WIDTH - totalW) >> 1;
  Widgets::drawText5x7_P(vx, 54, STR_FW_VER, COL_WHITE);
  g_display.fillRect(vx + vw + 4, 57, 2, 2, COL_WHITE);
  Widgets::drawText5x7_P(vx + vw + 10, 54, STR_FW_DATE, COL_WHITE);

  g_display.flush();
}

void Screens::renderModeSplash(AppMode mode) {
  uint8_t idx = (uint8_t)mode;
  if (idx > 7) idx = 0;

  g_display.clear();

  // Yellow Header Zone (y = 1..11): Mode index pill + OSGO badge
  char idxBuf[8];
  idxBuf[0] = '0';
  idxBuf[1] = (char)('1' + idx);
  idxBuf[2] = '/';
  idxBuf[3] = '0';
  idxBuf[4] = '8';
  idxBuf[5] = '\0';
  Widgets::drawPillFilled(0, 1, idxBuf);
  Widgets::drawPillOutlineRight_P(OLED_WIDTH, 1, STR_OSGO);

  // Blue Viewport Card (y = 17..63): custom mode icon + title + 2-line spec
  g_display.drawRoundRect(0, 17, OLED_WIDTH, 46, COL_WHITE);
  drawModeIcon(mode, 6, 26);

  const char *titleP = (const char *)pgm_read_ptr(&MS_TITLES[idx]);
  const char *subP   = (const char *)pgm_read_ptr(&MS_SUBS[idx]);
  const char *hintP  = (const char *)pgm_read_ptr(&MS_HINTS[idx]);

  Widgets::drawText5x7_P(40, 23, titleP, COL_WHITE);
  g_display.drawHLine(40, 32, 82, COL_WHITE);
  Widgets::drawText5x7_P(40, 36, subP, COL_WHITE);
  Widgets::drawText5x7_P(40, 47, hintP, COL_WHITE);

  g_display.flush();
}

void Screens::renderScope(const ScopeCaptureResult &cap,
                          float freqHz,
                          bool held,
                          bool oneShotArmed,
                          bool showHud) {
  g_display.clear();

  const bool hudVis = (showHud || held || oneShotArmed);
  const uint8_t yTop = BLUE_TOP;
  const uint8_t yBot = hudVis ? 51 : 62;
  const uint8_t yMid = (uint8_t)((yTop + yBot) >> 1);
  const uint8_t plotH = (uint8_t)(yBot - yTop);

  g_display.drawDottedHLine(0, yMid, OLED_WIDTH, 4);

  uint8_t minV = cap.minVal;
  uint8_t maxV = cap.maxVal;
  uint8_t span = (maxV > minV) ? (uint8_t)(maxV - minV) : 0;
  uint8_t mid  = cap.midVal;

  uint8_t prevY = yMid;
  for (uint8_t x = 0; x < OLED_WIDTH; ++x) {
    uint16_t idx = (uint16_t)cap.trigOffset + x;
    if (idx >= cap.sampleCount) idx = cap.sampleCount - 1;
    uint8_t s = g_dsp.wave[idx];

    uint8_t y;
    if (span < 10) {
      int16_t dy = (int16_t)s - (int16_t)mid;
      int16_t yy = (int16_t)yMid - (dy >> 1);
      if (yy < yTop) yy = yTop;
      if (yy > yBot) yy = yBot;
      y = (uint8_t)yy;
    } else {
      uint16_t rel = (uint16_t)(s - minV);
      uint8_t mapped = (uint8_t)((rel * plotH) / span);
      y = (uint8_t)(yBot - mapped);
    }

    if (x == 0) {
      g_display.setPixel(0, y, COL_WHITE);
    } else {
      g_display.drawVSegment(x, prevY, y, COL_WHITE);
    }
    prevY = y;
  }

  if (!hudVis) {
    g_display.flush();
    return;
  }

  Widgets::drawPillFilled_P(0, 1, STR_SCOPE);

  char tb[8];
  AdcFast::getTimebaseLabel(g_cfg.scopeTimeIdx, tb, sizeof(tb));
  int16_t tbW = Widgets::drawPillOutlineRight(OLED_WIDTH, 1, tb);

  if (oneShotArmed) {
    int16_t w = Widgets::textWidth5x7_P(STR_ARM) + 12;
    int16_t bx = OLED_WIDTH - tbW - 2 - w;
    g_display.fillRoundRect(bx, 1, w, 11, COL_WHITE);
    Widgets::drawText5x7_P(bx + 3, 3, STR_ARM, COL_BLACK);
    Widgets::drawDot(bx + w - 6, 5, true, COL_BLACK);
  } else if (held) {
    int16_t w = Widgets::textWidth5x7_P(STR_HOLD) + 6;
    int16_t bx = OLED_WIDTH - tbW - 2 - w;
    g_display.fillRoundRect(bx, 1, w, 11, COL_WHITE);
    Widgets::drawText5x7_P(bx + 3, 3, STR_HOLD, COL_BLACK);
  } else {
    int16_t w = Widgets::textWidth5x7_P(STR_TRIG) + 12;
    int16_t bx = OLED_WIDTH - tbW - 2 - w;
    g_display.fillRoundRect(bx, 1, w, 11, COL_BLACK);
    g_display.drawRoundRect(bx, 1, w, 11, COL_WHITE);
    Widgets::drawText5x7_P(bx + 3, 3, STR_TRIG, COL_WHITE);
    Widgets::drawDot(bx + w - 6, 5, cap.triggered, COL_WHITE);
  }

  char buf[16];
  char vStr[8];
  int16_t vppTenths = adcDeltaToTenthsV((int16_t)span);
  formatVoltsTenths(vppTenths, vStr, false);
  strcpy_P(buf, PSTR("Vpp:"));
  strcat(buf, vStr);
  Widgets::drawPillOutline(0, 53, buf);

  if (freqHz >= 15.0f) {
    NoteInfo ni;
    Pitch::freqToNote(freqHz, ni);
    formatFreqShort(freqHz, buf);
    if (ni.valid) {
      uint8_t l = (uint8_t)strlen(buf);
      buf[l++] = ' ';
      strcpy(&buf[l], ni.name);
    }
  } else {
    strcpy_P(buf, PSTR("--- Hz"));
  }
  Widgets::drawPillOutlineRight(OLED_WIDTH, 53, buf);

  g_display.flush();
}

void Screens::renderTuner(const TunerResult &res, bool held) {
  g_display.clear();

  Widgets::drawPillFilled_P(0, 1, STR_TUNER);

  if (held) {
    Widgets::drawPillFilled_P(OLED_WIDTH - (Widgets::textWidth5x7_P(STR_HOLD) + 6), 1, STR_HOLD);
  } else if (res.hasSignal) {
    Widgets::drawPillOutlineRight_P(OLED_WIDTH, 1, STR_IN);
  } else {
    Widgets::drawPillOutlineRight_P(OLED_WIDTH, 1, PSTR("--"));
  }

  char noNote[3];
  strcpy_P(noNote, PSTR("--"));
  Widgets::drawBigNote(52, 17, res.note.valid ? res.note.name : noNote, COL_WHITE);

  if (res.note.valid) {
    char cBuf[6];
    appendSigned(cBuf, res.note.cents, res.note.cents > 0);
    int16_t cw = (int16_t)strlen(cBuf) * 12;
    int16_t cx = 86;
    Widgets::drawText10x14(cx, 19, cBuf, COL_WHITE);
    Widgets::drawCentGlyph(cx + cw, 21, COL_WHITE);
  }

  g_display.drawHLine(14, 40, 101, COL_WHITE);
  for (int16_t tx = 14; tx <= 114; tx += 10) {
    int16_t h = (tx == 64) ? 7 : 3;
    int16_t ty = (tx == 64) ? 37 : 39;
    g_display.drawVLine(tx, ty, h, COL_WHITE);
  }

  if (res.note.valid) {
    int16_t nx = 64 + res.note.cents;
    if (nx < 14) nx = 14;
    if (nx > 114) nx = 114;
    g_display.fillRoundRect(nx - 2, 36, 5, 9, COL_WHITE);
    g_display.drawVLine(nx, 37, 7, COL_BLACK);
  }

  Widgets::drawText5x7_P(8, 45, PSTR("-50"), COL_WHITE);
  Widgets::drawText5x7_P(62, 45, PSTR("0"), COL_WHITE);
  Widgets::drawText5x7_P(103, 45, PSTR("+50"), COL_WHITE);

  char fBuf[14];
  if (res.note.valid && res.freqHz >= 20.0f) {
    uint32_t tenths = (uint32_t)(res.freqHz * 10.0f + 0.5f);
    char *p = appendULong(fBuf, tenths / 10UL);
    *p++ = '.';
    *p++ = (char)('0' + (tenths % 10UL));
    strcpy_P(p, PSTR(" Hz"));
  } else {
    strcpy_P(fBuf, PSTR("---.- Hz"));
  }
  Widgets::drawText5x7(16, 55, fBuf, COL_WHITE);

  if (res.locked) {
    int16_t lw = Widgets::textWidth5x7_P(STR_LOCKED) + 6;
    Widgets::drawPillFilled_P(OLED_WIDTH - lw, 53, STR_LOCKED);
  } else {
    Widgets::drawPillOutlineRight_P(OLED_WIDTH, 53, STR_LOCKED);
  }

  g_display.flush();
}

void Screens::renderFft(const FftResult &res, uint8_t spanIdx, bool held, bool showHud) {
  g_display.clear();

  const bool hudVis = (showHud || held);
  const uint8_t baseLineY = 54;
  const uint8_t maxBarH = hudVis ? 29 : 36;
  const uint8_t minPeakY = hudVis ? 25 : 17;

  for (uint8_t b = 0; b < FFT_BANDS; ++b) {
    uint8_t x = (uint8_t)(b * 4);
    uint8_t h = res.bars[b];
    if (h > maxBarH) h = maxBarH;
    if (h > 0) {
      g_display.fillRect(x, (int16_t)(baseLineY - h), 3, h, COL_WHITE);
    }
    uint8_t pk = g_aux32[b];
    if (pk > maxBarH) pk = maxBarH;
    if (pk > 1) {
      int16_t py = (int16_t)baseLineY - (int16_t)pk - 2;
      if (py >= minPeakY) {
        g_display.drawHLine(x, py, 3, COL_WHITE);
      }
    }
  }

  g_display.drawDottedHLine(0, baseLineY + 1, OLED_WIDTH, 2);

  Widgets::drawText5x7_P(0, 57, PSTR("50Hz"), COL_WHITE);
  const char *maxLabelP = (spanIdx == 0) ? PSTR("19kHz") : (spanIdx == 1 ? PSTR("9.6kHz") : PSTR("4.8kHz"));
  int16_t mw = Widgets::textWidth5x7_P(maxLabelP);
  Widgets::drawText5x7_P(OLED_WIDTH - mw, 57, maxLabelP, COL_WHITE);

  if (hudVis) {
    Widgets::drawPillFilled_P(0, 1, STR_FFT);

    char spanStr[8];
    FftFixed::getSpanLabel(spanIdx, spanStr, sizeof(spanStr));

    if (held) {
      int16_t hw = Widgets::textWidth5x7_P(STR_HOLD) + 6;
      Widgets::drawPillFilled_P(OLED_WIDTH - hw, 1, STR_HOLD);
      Widgets::drawPillOutlineRight(OLED_WIDTH - hw - 2, 1, spanStr);
    } else {
      int16_t bw = Widgets::drawPillOutlineRight_P(OLED_WIDTH, 1, STR_BARS);
      Widgets::drawPillOutlineRight(OLED_WIDTH - bw - 2, 1, spanStr);
    }

    char pkBuf[16];
    if (res.peakHz > 0) {
      strcpy_P(pkBuf, PSTR("PEAK:"));
      char *p = appendULong(pkBuf + 5, res.peakHz);
      strcpy_P(p, PSTR("Hz"));
    } else {
      strcpy_P(pkBuf, PSTR("PEAK: ---"));
    }
    int16_t pw = Widgets::textWidth5x7(pkBuf);
    Widgets::drawText5x7(OLED_WIDTH - pw, 17, pkBuf, COL_WHITE);
  }

  g_display.flush();
}

void Screens::renderRoll(uint8_t validSamples,
                         uint8_t rollTimeIdx,
                         uint32_t elapsedSec,
                         bool held,
                         bool showHud) {
  g_display.clear();

  const bool hudVis = (showHud || held);
  const uint8_t yTop = BLUE_TOP;
  const uint8_t yBot = hudVis ? 51 : 62;
  const uint8_t yMid = (uint8_t)((yTop + yBot) >> 1);
  const uint8_t plotH = (uint8_t)(yBot - yTop);

  g_display.drawDottedHLine(0, yMid, OLED_WIDTH, 4);

  uint8_t minV = 255, maxV = 0;
  uint8_t startX = (validSamples >= OLED_WIDTH) ? 0 : (uint8_t)(OLED_WIDTH - validSamples);

  for (uint8_t x = startX; x < OLED_WIDTH; ++x) {
    uint8_t v = g_dsp.wave[x];
    if (v < minV) minV = v;
    if (v > maxV) maxV = v;
  }

  uint8_t prevY = yMid;
  for (uint8_t x = startX; x < OLED_WIDTH; ++x) {
    uint8_t v = g_dsp.wave[x];
    uint8_t mapped = (uint8_t)(((uint16_t)v * plotH) / 255U);
    uint8_t y = (uint8_t)(yBot - mapped);
    if (x == startX) {
      g_display.setPixel(x, y, COL_WHITE);
    } else {
      g_display.drawVSegment(x, prevY, y, COL_WHITE);
    }
    prevY = y;
  }

  if (!hudVis) {
    g_display.flush();
    return;
  }

  Widgets::drawPillFilled_P(0, 1, STR_CV_ROLL);

  char rLbl[8];
  getRollLabel(rollTimeIdx, rLbl, sizeof(rLbl));
  int16_t rw = Widgets::drawPillOutlineRight(OLED_WIDTH, 1, rLbl);
  if (held) {
    int16_t hw = Widgets::textWidth5x7_P(STR_HOLD) + 6;
    Widgets::drawPillFilled_P(OLED_WIDTH - rw - 2 - hw, 1, STR_HOLD);
  }

  char tBuf[8];
  uint16_t mins = (uint16_t)((elapsedSec / 60UL) % 100UL);
  uint8_t secs = (uint8_t)(elapsedSec % 60UL);
  char *tp = appendTwoDigits(tBuf, mins);
  *tp++ = ':';
  appendTwoDigits(tp, secs);

  int16_t tw = Widgets::textWidth5x7(tBuf) + 16;
  g_display.fillRoundRect(0, 53, tw, 11, COL_BLACK);
  g_display.drawRoundRect(0, 53, tw, 11, COL_WHITE);
  Widgets::drawText5x7(3, 55, tBuf, COL_WHITE);
  Widgets::drawInfinityGlyph(tw - 12, 56, COL_WHITE);

  int16_t zeroAdc = ((g_cfg.adcRef == ADC_REF_1V1) ? 95 : 21) + g_cfg.zeroOffset;
  int16_t maxT = adcDeltaToTenthsV((int16_t)maxV - zeroAdc);
  int16_t minT = adcDeltaToTenthsV((int16_t)minV - zeroAdc);
  char sMax[8], sMin[8], mmBuf[18];
  formatVoltsTenths(maxT, sMax, true);
  formatVoltsTenths(minT, sMin, true);
  strcpy(mmBuf, sMax);
  uint8_t ml = (uint8_t)strlen(mmBuf);
  mmBuf[ml++] = '/';
  strcpy(&mmBuf[ml], sMin);
  Widgets::drawPillOutlineRight(OLED_WIDTH, 53, mmBuf);

  g_display.flush();
}

void Screens::renderClk(const ClkResult &res, uint8_t divIdx, bool held, bool showHud) {
  g_display.clear();

  // Yellow Header Zone (y = 1..11)
  Widgets::drawPillFilled_P(0, 1, STR_CLK_BPM);

  char dLbl[6];
  Analyzers::getClkDivLabel(divIdx, dLbl, sizeof(dLbl));
  int16_t dw = Widgets::drawPillOutlineRight(OLED_WIDTH, 1, dLbl);

  if (held) {
    int16_t hw = Widgets::textWidth5x7_P(STR_HOLD) + 6;
    Widgets::drawPillFilled_P(OLED_WIDTH - dw - 2 - hw, 1, STR_HOLD);
  } else {
    int16_t pw = Widgets::textWidth5x7_P(STR_PULSE) + 12;
    int16_t bx = OLED_WIDTH - dw - 2 - pw;
    g_display.fillRoundRect(bx, 1, pw, 11, COL_BLACK);
    g_display.drawRoundRect(bx, 1, pw, 11, COL_WHITE);
    Widgets::drawText5x7_P(bx + 3, 3, STR_PULSE, COL_WHITE);
    Widgets::drawDot(bx + pw - 6, 5, res.pulseHigh, COL_WHITE);
  }

  // Blue Viewport: Large BPM readout (y = 19..32) + Period pill
  char bpmBuf[8];
  if (res.hasSignal && res.bpmX10 > 0) {
    formatTenths(res.bpmX10, bpmBuf);
  } else {
    strcpy_P(bpmBuf, PSTR("---.-"));
  }
  Widgets::drawText10x14(6, 19, bpmBuf, COL_WHITE);
  Widgets::drawText5x7_P(70, 24, PSTR("BPM"), COL_WHITE);

  char perBuf[10];
  if (res.hasSignal && res.periodMs > 0) {
    char *p = appendULong(perBuf, res.periodMs);
    strcpy_P(p, PSTR("ms"));
  } else {
    strcpy_P(perBuf, PSTR("---ms"));
  }
  Widgets::drawPillOutlineRight(OLED_WIDTH, 19, perBuf);

  // Live scrolling gate/trigger timeline (y = 36..50)
  g_display.drawRoundRect(0, 36, OLED_WIDTH, 15, COL_WHITE);
  uint8_t prevY = 48;
  for (uint8_t x = 2; x < OLED_WIDTH - 2; ++x) {
    uint8_t y = (g_dsp.wave[x] != 0) ? 39 : 48;
    if (x == 2) g_display.setPixel(x, y, COL_WHITE);
    else        g_display.drawVSegment(x, prevY, y, COL_WHITE);
    prevY = y;
  }

  if (!showHud && !held) {
    g_display.flush();
    return;
  }

  // Bottom Blue HUD Pills (y = 53..63)
  char pwBuf[14];
  strcpy_P(pwBuf, PSTR("PW:"));
  if (res.hasSignal && res.pwMsX10 > 0) {
    char num[8];
    formatTenths(res.pwMsX10, num);
    strcat(pwBuf, num);
    strcat_P(pwBuf, PSTR("ms"));
  } else {
    strcat_P(pwBuf, PSTR("--.-"));
  }
  Widgets::drawPillOutline(0, 53, pwBuf);

  char dutyBuf[12];
  strcpy_P(dutyBuf, PSTR("DUTY:"));
  if (res.hasSignal) {
    char *p = appendULong(dutyBuf + 5, res.dutyPct);
    *p++ = '%';
    *p = '\0';
  } else {
    strcat_P(dutyBuf, PSTR("--%"));
  }
  Widgets::drawPillOutlineRight(OLED_WIDTH, 53, dutyBuf);

  g_display.flush();
}

void Screens::renderVu(const VuResult &res, bool held, bool showHud) {
  g_display.clear();

  // Yellow Header Zone (y = 1..11)
  Widgets::drawPillFilled_P(0, 1, STR_VU_DYN);

  const char *refP = (g_cfg.adcRef == ADC_REF_1V1) ? PSTR("1.1V") : PSTR("5.0V");
  int16_t rw = Widgets::drawPillOutlineRight_P(OLED_WIDTH, 1, refP);

  if (held) {
    int16_t hw = Widgets::textWidth5x7_P(STR_HOLD) + 6;
    Widgets::drawPillFilled_P(OLED_WIDTH - rw - 2 - hw, 1, STR_HOLD);
  } else if (res.clipped) {
    int16_t cw = Widgets::textWidth5x7_P(STR_CLIP) + 6;
    Widgets::drawPillFilled_P(OLED_WIDTH - rw - 2 - cw, 1, STR_CLIP);
  } else {
    Widgets::drawPillOutlineRight_P(OLED_WIDTH - rw - 2, 1, STR_OK);
  }

  // Blue Viewport: M3-inspired concentric capsule meters
  Widgets::drawText5x7_P(0, 18, PSTR("PK"), COL_WHITE);
  g_display.drawRoundRect(16, 17, 112, 9, COL_WHITE);
  if (res.peakBar > 0) {
    g_display.fillRect(18, 19, res.peakBar, 5, COL_WHITE);
  }
  if (res.peakHoldBar > 1) {
    g_display.drawVLine(18 + res.peakHoldBar, 18, 7, COL_WHITE);
  }

  Widgets::drawText5x7_P(0, 29, PSTR("RMS"), COL_WHITE);
  g_display.drawRoundRect(22, 28, 106, 9, COL_WHITE);
  if (res.rmsBar > 0) {
    g_display.fillRect(24, 30, res.rmsBar, 5, COL_WHITE);
  }

  // dB Scale Axis (y = 39..49)
  g_display.drawHLine(16, 39, 112, COL_WHITE);
  g_display.drawVLine(16, 39, 3, COL_WHITE);
  g_display.drawVLine(44, 39, 2, COL_WHITE);
  g_display.drawVLine(72, 39, 3, COL_WHITE);
  g_display.drawVLine(100, 39, 2, COL_WHITE);
  g_display.drawVLine(127, 39, 3, COL_WHITE);
  Widgets::drawText5x7_P(14, 43, PSTR("-24"), COL_WHITE);
  Widgets::drawText5x7_P(66, 43, PSTR("-6"), COL_WHITE);
  Widgets::drawText5x7_P(110, 43, PSTR("0dB"), COL_WHITE);

  if (!showHud && !held) {
    g_display.flush();
    return;
  }

  // Bottom Blue HUD Pills: Vpp + DC Offset in hundredths of a Volt
  char vppBuf[14];
  char vStr[8];
  int16_t vppTenths = adcDeltaToTenthsV((int16_t)res.spanAdc);
  formatVoltsTenths(vppTenths, vStr, false);
  strcpy_P(vppBuf, PSTR("Vpp:"));
  strcat(vppBuf, vStr);
  Widgets::drawPillOutline(0, 53, vppBuf);

  int32_t mvX100 = adcDeltaToMvX100(res.dcDeltaAdc);
  int16_t centiV = (int16_t)((mvX100 >= 0 ? (mvX100 + 500L) : (mvX100 - 500L)) / 1000L);
  char dcBuf[14];
  strcpy_P(dcBuf, PSTR("DC:"));
  char *p = dcBuf + 3;
  if (centiV < 0) {
    *p++ = '-';
    centiV = -centiV;
  } else {
    *p++ = '+';
  }
  uint16_t ucv = (uint16_t)centiV;
  p = appendULong(p, ucv / 100U);
  *p++ = '.';
  p = appendTwoDigits(p, ucv % 100U);
  *p++ = 'V';
  *p = '\0';
  Widgets::drawPillOutlineRight(OLED_WIDTH, 53, dcBuf);

  g_display.flush();
}

void Screens::renderFire(const FireResult &res, uint8_t sensIdx, bool held, bool showHud) {
  g_display.clear();

  const uint8_t yTop = (showHud || held) ? BLUE_TOP : 16;
  const uint8_t hSpan = (uint8_t)(OLED_HEIGHT - 1 - yTop); // 46 or 47 px

  for (uint8_t y = yTop; y < OLED_HEIGHT; ++y) {
    uint8_t bayerRow[4];
    for (uint8_t bx = 0; bx < 4; ++bx) {
      bayerRow[bx] = Visuals::getFireBayerThreshold(bx, y);
    }

    uint16_t dy = (uint16_t)(y - yTop) * (FIRE_ROWS - 1);
    uint8_t r0 = (uint8_t)(dy / hSpan);
    uint8_t frac = (uint8_t)(dy % hSpan);
    if (r0 >= FIRE_ROWS - 1) {
      r0 = FIRE_ROWS - 2;
      frac = hSpan;
    }
    const uint8_t *row0 = &g_dsp.wave[r0 * FIRE_COLS];
    const uint8_t *row1 = &g_dsp.wave[(r0 + 1) * FIRE_COLS];

    for (uint8_t col = 0; col < FIRE_COLS; ++col) {
      uint16_t v = ((uint16_t)row0[col] * (hSpan - frac) + (uint16_t)row1[col] * frac) / hSpan;
      uint8_t h4 = (uint8_t)(v >> 4); // 0..15
      uint8_t xBase = (uint8_t)(col << 2);
      for (uint8_t k = 0; k < 4; ++k) {
        if (h4 > bayerRow[k]) {
          g_display.setPixel(xBase + k, y, COL_WHITE);
        }
      }
    }
  }

  if (showHud || held) {
    Widgets::drawPillFilled_P(0, 1, STR_FIRE);

    char sensStr[4];
    sensStr[0] = (char)('0' + (1U << (sensIdx > 2 ? 2 : sensIdx)));
    sensStr[1] = 'x';
    sensStr[2] = '\0';

    if (held) {
      int16_t hw = Widgets::textWidth5x7_P(STR_HOLD) + 6;
      Widgets::drawPillFilled_P(OLED_WIDTH - hw, 1, STR_HOLD);
      Widgets::drawPillOutlineRight(OLED_WIDTH - hw - 2, 1, sensStr);
    } else {
      char pkBuf[12];
      strcpy_P(pkBuf, PSTR("PK:"));
      char *p = appendULong(pkBuf + 3, res.peakPct);
      *p++ = '%';
      *p = '\0';
      int16_t pw = Widgets::drawPillOutlineRight(OLED_WIDTH, 1, pkBuf);
      Widgets::drawPillOutlineRight(OLED_WIDTH - pw - 2, 1, sensStr);
    }
  }

  g_display.flush();
}

void Screens::renderBot(const BotResult &res, bool held) {
  g_display.clear();

  // Yellow Header Zone (y = 1..11)
  Widgets::drawPillFilled_P(0, 1, STR_BASS_BOT);

  if (held) {
    Widgets::drawPillFilled_P(OLED_WIDTH - (Widgets::textWidth5x7_P(STR_HOLD) + 6), 1, STR_HOLD);
  } else {
    const char *moodP = PSTR("GROOVE");
    bool fillMood = false;
    if (res.mood == 0) moodP = PSTR("SLEEP");
    else if (res.mood == 2) { moodP = PSTR("KICK!"); fillMood = true; }
    else if (res.mood == 3) { moodP = PSTR("ACID!"); fillMood = true; }

    if (fillMood) {
      int16_t mw = Widgets::textWidth5x7_P(moodP) + 6;
      Widgets::drawPillFilled_P(OLED_WIDTH - mw, 1, moodP);
    } else {
      Widgets::drawPillOutlineRight_P(OLED_WIDTH, 1, moodP);
    }
  }

  // Blue Viewport: Head frame + CV-tracking eyes + Live waveform mouth
  g_display.drawRoundRect(18, 17, 92, 46, COL_WHITE);
  g_display.drawRoundRect(32, 22, 20, 14, COL_WHITE);
  g_display.drawRoundRect(76, 22, 20, 14, COL_WHITE);

  if (res.mood == 0) {
    // Sleeping closed eyelids
    g_display.drawHLine(36, 29, 12, COL_WHITE);
    g_display.drawHLine(80, 29, 12, COL_WHITE);
  } else if (res.blinkCnt > 0) {
    // Cheeky kick wink
    g_display.drawHLine(36, 29, 12, COL_WHITE);
    g_display.fillRect(83 + res.eyeX, 26 + res.eyeY, 6, 6, COL_WHITE);
  } else {
    g_display.fillRect(39 + res.eyeX, 26 + res.eyeY, 6, 6, COL_WHITE);
    g_display.fillRect(83 + res.eyeX, 26 + res.eyeY, 6, 6, COL_WHITE);
  }

  // Live waveform mouth (x = 32..95, y = 43..54)
  g_display.drawRoundRect(28, 41, 72, 16, COL_WHITE);
  uint8_t span = (res.maxVal > res.minVal) ? (uint8_t)(res.maxVal - res.minVal) : 0;
  uint8_t mid = (uint8_t)(((uint16_t)res.minVal + res.maxVal) >> 1);
  uint8_t prevY = 49;
  for (uint8_t i = 0; i < 64; ++i) {
    uint8_t x = (uint8_t)(32 + i);
    uint8_t y = 49;
    if (span >= 8) {
      int16_t dy = (int16_t)g_dsp.wave[i * 2] - (int16_t)mid;
      int16_t mapped = 49 - ((dy * 10) / (int16_t)span);
      if (mapped < 43) mapped = 43;
      if (mapped > 54) mapped = 54;
      y = (uint8_t)mapped;
    }
    if (i == 0) g_display.setPixel(x, y, COL_WHITE);
    else        g_display.drawVSegment(x, prevY, y, COL_WHITE);
    prevY = y;
  }

  g_display.flush();
}

void Screens::renderQuickMenu(uint8_t selectedIdx, uint8_t scrollTop) {
  g_display.clear();
  Widgets::drawPillFilled_P(0, 1, STR_SEL_MODE);

  constexpr uint8_t TOTAL_ITEMS = 9;
  constexpr uint8_t VISIBLE_ROWS = 5;

  for (uint8_t r = 0; r < VISIBLE_ROWS; ++r) {
    uint8_t idx = (uint8_t)(scrollTop + r);
    if (idx >= TOTAL_ITEMS) break;
    const char *labelP = (const char *)pgm_read_ptr(&MENU_ITEMS[idx]);
    drawMenuRow(r, labelP, true, idx == selectedIdx);
  }
  drawMenuScrollbar(selectedIdx, TOTAL_ITEMS);

  g_display.flush();
}

void Screens::renderSettings(uint8_t selectedIdx, uint8_t scrollTop) {
  g_display.clear();
  Widgets::drawPillFilled_P(0, 1, STR_SETTINGS);

  constexpr uint8_t TOTAL_ITEMS = 8;
  constexpr uint8_t VISIBLE_ROWS = 5;

  char rowBuf[22];
  for (uint8_t r = 0; r < VISIBLE_ROWS; ++r) {
    uint8_t idx = (uint8_t)(scrollTop + r);
    if (idx >= TOTAL_ITEMS) break;

    switch (idx) {
      case 0:
        strcpy_P(rowBuf, PSTR("HUD: "));
        strcat_P(rowBuf, g_cfg.hudMode == HUD_AUTO ? PSTR("AUTO") :
                         (g_cfg.hudMode == HUD_ALWAYS ? PSTR("ALWAYS") : PSTR("FULL")));
        break;
      case 1:
        strcpy_P(rowBuf, PSTR("TRIG EDGE: "));
        strcat_P(rowBuf, g_cfg.trigFalling ? PSTR("FALL") : PSTR("RISE"));
        break;
      case 2:
        strcpy_P(rowBuf, PSTR("TRIG MODE: "));
        strcat_P(rowBuf, g_cfg.trigMode == TRIG_AUTO ? PSTR("AUTO") : PSTR("NORM"));
        break;
      case 3:
        strcpy_P(rowBuf, PSTR("OLED: "));
        strcat_P(rowBuf, g_cfg.oledType == OLED_SSD1306 ? PSTR("SSD1306") : PSTR("SH1106"));
        break;
      case 4:
        strcpy_P(rowBuf, PSTR("ADC REF: "));
        strcat_P(rowBuf, g_cfg.adcRef == ADC_REF_1V1 ? PSTR("1.1V") : PSTR("5.0V"));
        break;
      case 5:
        strcpy_P(rowBuf, PSTR("FLIP 180: "));
        strcat_P(rowBuf, g_cfg.flipScreen ? PSTR("ON") : PSTR("OFF"));
        break;
      case 6:
        strcpy_P(rowBuf, PSTR("ZERO CAL: "));
        appendSigned(rowBuf + 10, g_cfg.zeroOffset, true);
        break;
      case 7:
      default:
        strcpy_P(rowBuf, PSTR("< BACK"));
        break;
    }

    drawMenuRow(r, rowBuf, false, idx == selectedIdx);
  }
  drawMenuScrollbar(selectedIdx, TOTAL_ITEMS);

  g_display.flush();
}
