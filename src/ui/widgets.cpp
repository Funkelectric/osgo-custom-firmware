#include "widgets.h"
#include <string.h>

namespace {
// Standard 5x7 ASCII font (0x20..0x7E) in PROGMEM (column-major, LSB = top pixel)
const uint8_t FONT5X7[] PROGMEM = {
  0x00, 0x00, 0x00, 0x00, 0x00, // ' '
  0x00, 0x00, 0x5F, 0x00, 0x00, // '!'
  0x00, 0x07, 0x00, 0x07, 0x00, // '"'
  0x14, 0x7F, 0x14, 0x7F, 0x14, // '#'
  0x24, 0x2A, 0x7F, 0x2A, 0x12, // '$'
  0x23, 0x13, 0x08, 0x64, 0x62, // '%'
  0x36, 0x49, 0x55, 0x22, 0x50, // '&'
  0x00, 0x05, 0x03, 0x00, 0x00, // '''
  0x00, 0x1C, 0x22, 0x41, 0x00, // '('
  0x00, 0x41, 0x22, 0x1C, 0x00, // ')'
  0x14, 0x08, 0x3E, 0x08, 0x14, // '*'
  0x08, 0x08, 0x3E, 0x08, 0x08, // '+'
  0x00, 0x50, 0x30, 0x00, 0x00, // ','
  0x08, 0x08, 0x08, 0x08, 0x08, // '-'
  0x00, 0x60, 0x60, 0x00, 0x00, // '.'
  0x20, 0x10, 0x08, 0x04, 0x02, // '/'
  0x3E, 0x51, 0x49, 0x45, 0x3E, // '0'
  0x00, 0x42, 0x7F, 0x40, 0x00, // '1'
  0x42, 0x61, 0x51, 0x49, 0x46, // '2'
  0x21, 0x41, 0x45, 0x4B, 0x31, // '3'
  0x18, 0x14, 0x12, 0x7F, 0x10, // '4'
  0x27, 0x45, 0x45, 0x45, 0x39, // '5'
  0x3C, 0x4A, 0x49, 0x49, 0x30, // '6'
  0x01, 0x71, 0x09, 0x05, 0x03, // '7'
  0x36, 0x49, 0x49, 0x49, 0x36, // '8'
  0x06, 0x49, 0x49, 0x29, 0x1E, // '9'
  0x00, 0x36, 0x36, 0x00, 0x00, // ':'
  0x00, 0x56, 0x36, 0x00, 0x00, // ';'
  0x08, 0x14, 0x22, 0x41, 0x00, // '<'
  0x14, 0x14, 0x14, 0x14, 0x14, // '='
  0x00, 0x41, 0x22, 0x14, 0x08, // '>'
  0x02, 0x01, 0x51, 0x09, 0x06, // '?'
  0x32, 0x49, 0x79, 0x41, 0x3E, // '@'
  0x7E, 0x11, 0x11, 0x11, 0x7E, // 'A'
  0x7F, 0x49, 0x49, 0x49, 0x36, // 'B'
  0x3E, 0x41, 0x41, 0x41, 0x22, // 'C'
  0x7F, 0x41, 0x41, 0x22, 0x1C, // 'D'
  0x7F, 0x49, 0x49, 0x49, 0x41, // 'E'
  0x7F, 0x09, 0x09, 0x09, 0x01, // 'F'
  0x3E, 0x41, 0x49, 0x49, 0x7A, // 'G'
  0x7F, 0x08, 0x08, 0x08, 0x7F, // 'H'
  0x00, 0x41, 0x7F, 0x41, 0x00, // 'I'
  0x20, 0x40, 0x41, 0x3F, 0x01, // 'J'
  0x7F, 0x08, 0x14, 0x22, 0x41, // 'K'
  0x7F, 0x40, 0x40, 0x40, 0x40, // 'L'
  0x7F, 0x02, 0x0C, 0x02, 0x7F, // 'M'
  0x7F, 0x04, 0x08, 0x10, 0x7F, // 'N'
  0x3E, 0x41, 0x41, 0x41, 0x3E, // 'O'
  0x7F, 0x09, 0x09, 0x09, 0x06, // 'P'
  0x3E, 0x41, 0x51, 0x21, 0x5E, // 'Q'
  0x7F, 0x09, 0x19, 0x29, 0x46, // 'R'
  0x46, 0x49, 0x49, 0x49, 0x31, // 'S'
  0x01, 0x01, 0x7F, 0x01, 0x01, // 'T'
  0x3F, 0x40, 0x40, 0x40, 0x3F, // 'U'
  0x1F, 0x20, 0x40, 0x20, 0x1F, // 'V'
  0x3F, 0x40, 0x38, 0x40, 0x3F, // 'W'
  0x63, 0x14, 0x08, 0x14, 0x63, // 'X'
  0x07, 0x08, 0x70, 0x08, 0x07, // 'Y'
  0x61, 0x51, 0x49, 0x45, 0x43, // 'Z'
  0x00, 0x7F, 0x41, 0x41, 0x00, // '['
  0x02, 0x04, 0x08, 0x10, 0x20, // '\'
  0x00, 0x41, 0x41, 0x7F, 0x00, // ']'
  0x04, 0x02, 0x01, 0x02, 0x04, // '^'
  0x40, 0x40, 0x40, 0x40, 0x40, // '_'
  0x00, 0x01, 0x02, 0x04, 0x00, // '`'
  0x20, 0x54, 0x54, 0x54, 0x78, // 'a'
  0x7F, 0x48, 0x44, 0x44, 0x38, // 'b'
  0x38, 0x44, 0x44, 0x44, 0x20, // 'c'
  0x38, 0x44, 0x44, 0x48, 0x7F, // 'd'
  0x38, 0x54, 0x54, 0x54, 0x18, // 'e'
  0x08, 0x7E, 0x09, 0x01, 0x02, // 'f'
  0x0C, 0x52, 0x52, 0x52, 0x3E, // 'g'
  0x7F, 0x08, 0x04, 0x04, 0x78, // 'h'
  0x00, 0x44, 0x7D, 0x40, 0x00, // 'i'
  0x20, 0x40, 0x44, 0x3D, 0x00, // 'j'
  0x7F, 0x10, 0x28, 0x44, 0x00, // 'k'
  0x00, 0x41, 0x7F, 0x40, 0x00, // 'l'
  0x7C, 0x04, 0x18, 0x04, 0x78, // 'm'
  0x7C, 0x08, 0x04, 0x04, 0x78, // 'n'
  0x38, 0x44, 0x44, 0x44, 0x38, // 'o'
  0x7C, 0x14, 0x14, 0x14, 0x08, // 'p'
  0x08, 0x14, 0x14, 0x18, 0x7C, // 'q'
  0x7C, 0x08, 0x04, 0x04, 0x08, // 'r'
  0x48, 0x54, 0x54, 0x54, 0x20, // 's'
  0x04, 0x3F, 0x44, 0x40, 0x20, // 't'
  0x3C, 0x40, 0x40, 0x20, 0x7C, // 'u'
  0x1C, 0x20, 0x40, 0x20, 0x1C, // 'v'
  0x3C, 0x40, 0x30, 0x40, 0x3C, // 'w'
  0x44, 0x28, 0x10, 0x28, 0x44, // 'x'
  0x0C, 0x50, 0x50, 0x50, 0x3C, // 'y'
  0x44, 0x64, 0x54, 0x4C, 0x44, // 'z'
  0x00, 0x08, 0x36, 0x41, 0x00, // '{'
  0x00, 0x00, 0x7F, 0x00, 0x00, // '|'
  0x00, 0x41, 0x36, 0x08, 0x00, // '}'
  0x10, 0x08, 0x08, 0x10, 0x08  // '~'
};

// Geometric 3x-like crisp bold strokes for Tuner big note (12px wide x 18px tall)
// Drawn with smooth 2px thick primitives so every glyph looks sharp & Material-clean
void drawThickV(int16_t x, int16_t y0, int16_t y1, Color1Bit c) {
  g_display.fillRect(x, y0, 2, (int16_t)(y1 - y0 + 1), c);
}
void drawThickH(int16_t x0, int16_t x1, int16_t y, Color1Bit c) {
  g_display.fillRect(x0, y, (int16_t)(x1 - x0 + 1), 2, c);
}
void drawThickDiag(int16_t x0, int16_t y0, int16_t x1, int16_t y1, Color1Bit c) {
  g_display.drawLine(x0, y0, x1, y1, c);
  g_display.drawLine(x0 + 1, y0, x1 + 1, y1, c);
}

void drawBigChar(int16_t x, int16_t y, char ch, Color1Bit c) {
  // Bounding box: 12w x 18h (x..x+11, y..y+17)
  switch (ch) {
    case 'A':
      drawThickDiag(x + 5, y, x, y + 17, c);
      drawThickDiag(x + 5, y, x + 10, y + 17, c);
      drawThickH(x + 2, x + 9, y + 11, c);
      break;
    case 'B':
      drawThickV(x, y, y + 17, c);
      drawThickH(x, x + 8, y, c);
      drawThickH(x, x + 8, y + 8, c);
      drawThickH(x, x + 8, y + 16, c);
      drawThickV(x + 9, y + 2, y + 7, c);
      drawThickV(x + 9, y + 10, y + 15, c);
      break;
    case 'C':
      drawThickV(x, y + 2, y + 15, c);
      drawThickH(x + 2, x + 9, y, c);
      drawThickH(x + 2, x + 9, y + 16, c);
      g_display.fillRect(x + 9, y + 2, 2, 2, c);
      g_display.fillRect(x + 9, y + 14, 2, 2, c);
      break;
    case 'D':
      drawThickV(x, y, y + 17, c);
      drawThickH(x, x + 7, y, c);
      drawThickH(x, x + 7, y + 16, c);
      drawThickV(x + 9, y + 3, y + 14, c);
      g_display.fillRect(x + 8, y + 1, 2, 2, c);
      g_display.fillRect(x + 8, y + 15, 2, 2, c);
      break;
    case 'E':
      drawThickV(x, y, y + 17, c);
      drawThickH(x, x + 10, y, c);
      drawThickH(x, x + 8, y + 8, c);
      drawThickH(x, x + 10, y + 16, c);
      break;
    case 'F':
      drawThickV(x, y, y + 17, c);
      drawThickH(x, x + 10, y, c);
      drawThickH(x, x + 8, y + 8, c);
      break;
    case 'G':
      drawThickV(x, y + 2, y + 15, c);
      drawThickH(x + 2, x + 9, y, c);
      drawThickH(x + 2, x + 9, y + 16, c);
      drawThickV(x + 9, y + 9, y + 15, c);
      drawThickH(x + 6, x + 10, y + 9, c);
      g_display.fillRect(x + 9, y + 2, 2, 2, c);
      break;
    case '#':
      drawThickV(x + 2, y + 1, y + 13, c);
      drawThickV(x + 6, y + 1, y + 13, c);
      drawThickH(x, x + 9, y + 4, c);
      drawThickH(x, x + 9, y + 9, c);
      break;
    case '-':
      drawThickH(x + 1, x + 9, y + 8, c);
      break;
    case '0':
      drawThickV(x, y + 2, y + 15, c);
      drawThickV(x + 9, y + 2, y + 15, c);
      drawThickH(x + 2, x + 8, y, c);
      drawThickH(x + 2, x + 8, y + 16, c);
      break;
    case '1':
      drawThickV(x + 5, y, y + 17, c);
      drawThickH(x + 2, x + 8, y + 16, c);
      drawThickDiag(x + 2, y + 3, x + 5, y, c);
      break;
    case '2':
      drawThickH(x + 1, x + 8, y, c);
      drawThickV(x + 9, y + 2, y + 7, c);
      drawThickH(x + 2, x + 8, y + 8, c);
      drawThickV(x, y + 10, y + 15, c);
      drawThickH(x, x + 10, y + 16, c);
      break;
    case '3':
      drawThickH(x + 1, x + 8, y, c);
      drawThickH(x + 3, x + 8, y + 8, c);
      drawThickH(x + 1, x + 8, y + 16, c);
      drawThickV(x + 9, y + 2, y + 7, c);
      drawThickV(x + 9, y + 10, y + 15, c);
      break;
    case '4':
      drawThickV(x, y, y + 9, c);
      drawThickH(x, x + 10, y + 9, c);
      drawThickV(x + 7, y, y + 17, c);
      break;
    case '5':
      drawThickH(x, x + 10, y, c);
      drawThickV(x, y, y + 8, c);
      drawThickH(x, x + 8, y + 8, c);
      drawThickV(x + 9, y + 10, y + 15, c);
      drawThickH(x + 1, x + 8, y + 16, c);
      break;
    case '6':
      drawThickV(x, y + 2, y + 15, c);
      drawThickH(x + 2, x + 8, y, c);
      drawThickH(x, x + 8, y + 8, c);
      drawThickH(x + 2, x + 8, y + 16, c);
      drawThickV(x + 9, y + 10, y + 15, c);
      break;
    case '7':
      drawThickH(x, x + 10, y, c);
      drawThickDiag(x + 9, y + 2, x + 3, y + 17, c);
      break;
    case '8':
      drawThickV(x, y + 2, y + 7, c);
      drawThickV(x, y + 10, y + 15, c);
      drawThickV(x + 9, y + 2, y + 7, c);
      drawThickV(x + 9, y + 10, y + 15, c);
      drawThickH(x + 2, x + 8, y, c);
      drawThickH(x + 2, x + 8, y + 8, c);
      drawThickH(x + 2, x + 8, y + 16, c);
      break;
    case '9':
      drawThickV(x, y + 2, y + 7, c);
      drawThickV(x + 9, y + 2, y + 15, c);
      drawThickH(x + 2, x + 8, y, c);
      drawThickH(x + 2, x + 9, y + 8, c);
      drawThickH(x + 2, x + 8, y + 16, c);
      break;
    default:
      break;
  }
}
} // namespace

void Widgets::drawChar5x7(int16_t x, int16_t y, char ch, Color1Bit c) {
  if (ch < 0x20 || ch > 0x7E) ch = '?';
  uint16_t base = (uint16_t)(ch - 0x20) * 5U;
  for (uint8_t col = 0; col < 5; ++col) {
    uint8_t bits = pgm_read_byte(&FONT5X7[base + col]);
    for (uint8_t row = 0; row < 7; ++row) {
      if (bits & (1U << row)) {
        g_display.setPixel(x + col, y + row, c);
      }
    }
  }
}

void Widgets::drawText5x7(int16_t x, int16_t y, const char *str, Color1Bit c) {
  while (*str) {
    drawChar5x7(x, y, *str++, c);
    x += 6;
  }
}

void Widgets::drawText5x7_P(int16_t x, int16_t y, const char *strP, Color1Bit c) {
  char ch;
  while ((ch = (char)pgm_read_byte(strP++)) != '\0') {
    drawChar5x7(x, y, ch, c);
    x += 6;
  }
}

int16_t Widgets::textWidth5x7(const char *str) {
  int16_t len = (int16_t)strlen(str);
  return (len > 0) ? (len * 6 - 1) : 0;
}

int16_t Widgets::textWidth5x7_P(const char *strP) {
  int16_t len = (int16_t)strlen_P(strP);
  return (len > 0) ? (len * 6 - 1) : 0;
}

void Widgets::drawText10x14(int16_t x, int16_t y, const char *str, Color1Bit c) {
  while (*str) {
    char ch = *str++;
    if (ch < 0x20 || ch > 0x7E) ch = '?';
    uint16_t base = (uint16_t)(ch - 0x20) * 5U;
    for (uint8_t col = 0; col < 5; ++col) {
      uint8_t bits = pgm_read_byte(&FONT5X7[base + col]);
      for (uint8_t row = 0; row < 7; ++row) {
        if (bits & (1U << row)) {
          g_display.fillRect(x + col * 2, y + row * 2, 2, 2, c);
        }
      }
    }
    x += 12;
  }
}

void Widgets::drawBigNote(int16_t cx, int16_t y, const char *noteStr, Color1Bit c) {
  uint8_t len = (uint8_t)strlen(noteStr);
  if (len == 0) return;
  int16_t totalW = (int16_t)len * 14 - 3;
  int16_t x = cx - (totalW >> 1);
  for (uint8_t i = 0; i < len; ++i) {
    drawBigChar(x, y, noteStr[i], c);
    x += (noteStr[i] == '#') ? 12 : 14;
  }
}

void Widgets::drawCentGlyph(int16_t x, int16_t y, Color1Bit c) {
  // Compact 5x9 'c' with vertical strike
  g_display.drawVLine(x + 2, y, 9, c);
  g_display.drawHLine(x + 1, y + 2, 3, c);
  g_display.drawVLine(x, y + 3, 3, c);
  g_display.drawHLine(x + 1, y + 6, 3, c);
}

void Widgets::drawInfinityGlyph(int16_t x, int16_t y, Color1Bit c) {
  // 9x5 infinity symbol
  g_display.drawHLine(x + 1, y, 2, c);
  g_display.drawHLine(x + 6, y, 2, c);
  g_display.drawHLine(x + 1, y + 4, 2, c);
  g_display.drawHLine(x + 6, y + 4, 2, c);
  g_display.drawVLine(x, y + 1, 3, c);
  g_display.drawVLine(x + 8, y + 1, 3, c);
  g_display.setPixel(x + 3, y + 1, c);
  g_display.setPixel(x + 5, y + 1, c);
  g_display.setPixel(x + 4, y + 2, c);
  g_display.setPixel(x + 3, y + 3, c);
  g_display.setPixel(x + 5, y + 3, c);
}

void Widgets::drawDot(int16_t x, int16_t y, bool filled, Color1Bit c) {
  if (filled) {
    g_display.fillRect(x, y, 3, 3, c);
  } else {
    g_display.drawHLine(x, y, 3, c);
    g_display.setPixel(x, y + 1, c);
    g_display.setPixel(x + 2, y + 1, c);
    g_display.drawHLine(x, y + 2, 3, c);
  }
}

int16_t Widgets::drawPillFilled(int16_t x, int16_t y, const char *text) {
  int16_t w = textWidth5x7(text) + 6;
  g_display.fillRoundRect(x, y, w, 11, COL_WHITE);
  drawText5x7(x + 3, y + 2, text, COL_BLACK);
  return w;
}

int16_t Widgets::drawPillFilled_P(int16_t x, int16_t y, const char *textP) {
  int16_t w = textWidth5x7_P(textP) + 6;
  g_display.fillRoundRect(x, y, w, 11, COL_WHITE);
  drawText5x7_P(x + 3, y + 2, textP, COL_BLACK);
  return w;
}

int16_t Widgets::drawPillOutline(int16_t x, int16_t y, const char *text) {
  int16_t w = textWidth5x7(text) + 6;
  g_display.fillRoundRect(x, y, w, 11, COL_BLACK);
  g_display.drawRoundRect(x, y, w, 11, COL_WHITE);
  drawText5x7(x + 3, y + 2, text, COL_WHITE);
  return w;
}

int16_t Widgets::drawPillOutline_P(int16_t x, int16_t y, const char *textP) {
  int16_t w = textWidth5x7_P(textP) + 6;
  g_display.fillRoundRect(x, y, w, 11, COL_BLACK);
  g_display.drawRoundRect(x, y, w, 11, COL_WHITE);
  drawText5x7_P(x + 3, y + 2, textP, COL_WHITE);
  return w;
}

int16_t Widgets::drawPillOutlineRight(int16_t xRight, int16_t y, const char *text) {
  int16_t w = textWidth5x7(text) + 6;
  drawPillOutline(xRight - w, y, text);
  return w;
}

int16_t Widgets::drawPillOutlineRight_P(int16_t xRight, int16_t y, const char *textP) {
  int16_t w = textWidth5x7_P(textP) + 6;
  drawPillOutline_P(xRight - w, y, textP);
  return w;
}
