#pragma once
#include "display.h"
#include <avr/pgmspace.h>
#include <stdint.h>

class Widgets {
public:
  // 5x7 crisp pixel font (6 px advance per char)
  static void drawChar5x7(int16_t x, int16_t y, char ch, Color1Bit c = COL_WHITE);
  static void drawText5x7(int16_t x, int16_t y, const char *str, Color1Bit c = COL_WHITE);
  static void drawText5x7_P(int16_t x, int16_t y, const char *strP, Color1Bit c = COL_WHITE);
  static int16_t textWidth5x7(const char *str);
  static int16_t textWidth5x7_P(const char *strP);

  // Scaled 2x 5x7 (10x14) for secondary big numbers (e.g. cents "-2c")
  static void drawText10x14(int16_t x, int16_t y, const char *str, Color1Bit c = COL_WHITE);

  // Pixel-perfect 12x20 geometric font for Tuner note ("A4", "C#3", "--")
  static void drawBigNote(int16_t cx, int16_t y, const char *noteStr, Color1Bit c = COL_WHITE);

  // Small icons
  static void drawCentGlyph(int16_t x, int16_t y, Color1Bit c = COL_WHITE);
  static void drawInfinityGlyph(int16_t x, int16_t y, Color1Bit c = COL_WHITE);
  static void drawDot(int16_t x, int16_t y, bool filled, Color1Bit c = COL_WHITE);

  // Material-Dark OLED Pill Badges (11px high)
  static int16_t drawPillFilled(int16_t x, int16_t y, const char *text);
  static int16_t drawPillFilled_P(int16_t x, int16_t y, const char *textP);
  static int16_t drawPillOutline(int16_t x, int16_t y, const char *text);
  static int16_t drawPillOutline_P(int16_t x, int16_t y, const char *textP);

  // Right-aligned pill helper (xRight is the right edge pixel + 1)
  static int16_t drawPillOutlineRight(int16_t xRight, int16_t y, const char *text);
  static int16_t drawPillOutlineRight_P(int16_t xRight, int16_t y, const char *textP);
};
