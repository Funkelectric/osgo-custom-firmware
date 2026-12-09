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
const char STR_SEL_MODE[]  PROGMEM = "SELECT MODE";
const char STR_SETTINGS[]  PROGMEM = "SETTINGS";
const char STR_HOLD[]      PROGMEM = "HOLD";
const char STR_ARM[]       PROGMEM = "ARM";
const char STR_TRIG[]      PROGMEM = "TRIG";
const char STR_BARS[]      PROGMEM = "BARS";
const char STR_LOCKED[]    PROGMEM = "LOCKED";
const char STR_IN[]        PROGMEM = "IN";

const char MENU_0[] PROGMEM = "AUDIO SCOPE";
const char MENU_1[] PROGMEM = "CHROMATIC TUNER";
const char MENU_2[] PROGMEM = "FFT SPECTRUM";
const char MENU_3[] PROGMEM = "CV ROLL";
const char MENU_4[] PROGMEM = "SETTINGS";

const char *const MENU_ITEMS[5] PROGMEM = {
  MENU_0, MENU_1, MENU_2, MENU_3, MENU_4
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

int16_t adcDeltaToTenthsV(int16_t delta) {
  uint32_t mvPerStepX100 = (g_cfg.adcRef == ADC_REF_1V1)
                             ? MV_PER_STEP_1V1_X100
                             : MV_PER_STEP_5V0_X100;
  int32_t mvX100 = (int32_t)delta * (int32_t)mvPerStepX100;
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

void Screens::renderScope(const ScopeCaptureResult &cap,
                          float freqHz,
                          bool held,
                          bool oneShotArmed,
                          bool showHud) {
  g_display.clear();

  // Keep waveform strictly inside the Blue Zone (y = 17..62) so it never splits into yellow
  const bool hudVis = (showHud || held || oneShotArmed);
  const uint8_t yTop = BLUE_TOP;
  const uint8_t yBot = hudVis ? 51 : 62;
  const uint8_t yMid = (uint8_t)((yTop + yBot) >> 1);
  const uint8_t plotH = (uint8_t)(yBot - yTop);

  // Center dotted reference line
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

  // Yellow Header Zone (y = 0..11)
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

  // Bottom Blue HUD Pills (y = 53..63)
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

  // Yellow Header Zone (y = 1..11)
  Widgets::drawPillFilled_P(0, 1, STR_TUNER);

  if (held) {
    Widgets::drawPillFilled_P(OLED_WIDTH - (Widgets::textWidth5x7_P(STR_HOLD) + 6), 1, STR_HOLD);
  } else if (res.hasSignal) {
    Widgets::drawPillOutlineRight_P(OLED_WIDTH, 1, STR_IN);
  } else {
    Widgets::drawPillOutlineRight_P(OLED_WIDTH, 1, PSTR("--"));
  }

  // Blue Zone (y = 17..63): Big Note (y = 17..34)
  char noNote[3];
  strcpy_P(noNote, PSTR("--"));
  Widgets::drawBigNote(52, 17, res.note.valid ? res.note.name : noNote, COL_WHITE);

  // Cents readout on right of big note (y = 19..32)
  if (res.note.valid) {
    char cBuf[6];
    appendSigned(cBuf, res.note.cents, res.note.cents > 0);
    int16_t cw = (int16_t)strlen(cBuf) * 12;
    int16_t cx = 86;
    Widgets::drawText10x14(cx, 19, cBuf, COL_WHITE);
    Widgets::drawCentGlyph(cx + cw, 21, COL_WHITE);
  }

  // Horizontal tuning bar (y = 37..44)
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

  // Scale labels -50, 0, +50 (y = 45..51)
  Widgets::drawText5x7_P(8, 45, PSTR("-50"), COL_WHITE);
  Widgets::drawText5x7_P(62, 45, PSTR("0"), COL_WHITE);
  Widgets::drawText5x7_P(103, 45, PSTR("+50"), COL_WHITE);

  // Bottom frequency readout (y = 55) + LOCKED pill (y = 53..63)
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
  // Keep all 32 bars + peak dots cleanly in the Blue Zone (y >= 17)
  const uint8_t baseLineY = 54;
  const uint8_t maxBarH = hudVis ? 29 : 36; // max top y = 25 (below PEAK text) or 18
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
    // Yellow Header Zone (y = 1..11)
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

    // Blue Sub-header PEAK readout (y = 17..23, safely below y=15 yellow split!)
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

  // Yellow Header Zone (y = 1..11)
  Widgets::drawPillFilled_P(0, 1, STR_CV_ROLL);

  char rLbl[8];
  getRollLabel(rollTimeIdx, rLbl, sizeof(rLbl));
  int16_t rw = Widgets::drawPillOutlineRight(OLED_WIDTH, 1, rLbl);
  if (held) {
    int16_t hw = Widgets::textWidth5x7_P(STR_HOLD) + 6;
    Widgets::drawPillFilled_P(OLED_WIDTH - rw - 2 - hw, 1, STR_HOLD);
  }

  // Bottom Blue HUD Pills (y = 53..63)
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

void Screens::renderQuickMenu(uint8_t selectedIdx) {
  g_display.clear();
  // Yellow Header Zone (y = 1..11)
  Widgets::drawPillFilled_P(0, 1, STR_SEL_MODE);

  // Blue List Zone (y = 17..61, 5 rows x 9px = 45px, completely inside blue zone)
  for (uint8_t i = 0; i < 5; ++i) {
    int16_t y = 17 + (int16_t)i * 9;
    const char *labelP = (const char *)pgm_read_ptr(&MENU_ITEMS[i]);
    if (i == selectedIdx) {
      g_display.fillRoundRect(0, y, 121, 9, COL_WHITE);
      Widgets::drawDot(4, y + 3, true, COL_BLACK);
      Widgets::drawText5x7_P(10, y + 1, labelP, COL_BLACK);
    } else {
      Widgets::drawText5x7_P(10, y + 1, labelP, COL_WHITE);
    }
  }

  // Subtle vertical scrollbar on far right inside Blue Zone
  g_display.drawVLine(125, 17, 45, COL_WHITE);
  int16_t thumbY = 17 + (int16_t)selectedIdx * 8;
  g_display.fillRect(124, thumbY, 3, 13, COL_WHITE);

  g_display.flush();
}

void Screens::renderSettings(uint8_t selectedIdx, uint8_t scrollTop) {
  g_display.clear();
  // Yellow Header Zone (y = 1..11)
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
        strcpy_P(rowBuf, PSTR("ZERO TRIM: "));
        appendSigned(rowBuf + 11, g_cfg.zeroOffset, true);
        break;
      case 7:
      default:
        strcpy_P(rowBuf, PSTR("< BACK"));
        break;
    }

    int16_t y = 17 + (int16_t)r * 9;
    if (idx == selectedIdx) {
      g_display.fillRoundRect(0, y, 121, 9, COL_WHITE);
      Widgets::drawDot(4, y + 3, true, COL_BLACK);
      Widgets::drawText5x7(10, y + 1, rowBuf, COL_BLACK);
    } else {
      Widgets::drawText5x7(10, y + 1, rowBuf, COL_WHITE);
    }
  }

  g_display.drawVLine(125, 17, 45, COL_WHITE);
  int16_t thumbY = 17 + ((int16_t)selectedIdx * 34) / (TOTAL_ITEMS - 1);
  g_display.fillRect(124, thumbY, 3, 11, COL_WHITE);

  g_display.flush();
}
