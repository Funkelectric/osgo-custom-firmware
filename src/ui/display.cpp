#include "display.h"
#include <Arduino.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <string.h>

OledI2cDisplay g_display;

namespace {
const uint8_t INIT_CMDS[] PROGMEM = {
  0xAE,       // Display OFF
  0xD5, 0x80, // Set display clock divide ratio/oscillator freq
  0xA8, 0x3F, // Multiplex ratio 64 (0x3F)
  0xD3, 0x00, // Display offset = 0
  0x40,       // Start line = 0
  0x8D, 0x14, // Charge pump ON (SSD1306)
  0x20, 0x02, // Page addressing mode (works on both SSD1306 & SH1106)
  0xA1,       // Segment remap (normal)
  0xC8,       // COM output scan direction (normal)
  0xDA, 0x12, // COM pins hardware config
  0x81, 0xCF, // Contrast
  0xD9, 0xF1, // Pre-charge period
  0xDB, 0x40, // VCOMH deselect level
  0xA4,       // Entire display ON (resume from RAM)
  0xA6,       // Normal display (non-inverted)
  0xAF        // Display ON
};

inline bool waitTwint() {
  uint16_t guard = 2500;
  while (!(TWCR & (1 << TWINT))) {
    if (--guard == 0) return false;
  }
  return true;
}

inline void waitTwsto() {
  uint16_t guard = 500;
  while ((TWCR & (1 << TWSTO)) && --guard) {
  }
}
} // namespace

void OledI2cDisplay::twiInit(bool fast800k) {
  TWCR = 0; // Reset TWI peripheral cleanly before reconfiguring
  PORTC |= (1 << 4) | (1 << 5);
  TWSR = 0x00; // Prescaler = 1
  // 16 MHz / (16 + 2 * TWBR): TWBR=2 -> 800 kHz; TWBR=12 -> 400 kHz
  TWBR = fast800k ? 2 : 12;
  TWCR = (1 << TWEN);
  m_fastClock = fast800k;
}

void OledI2cDisplay::twiRecoverAndFallback() {
  twiStop();
  if (m_fastClock) {
    twiInit(false);
  }
}

bool OledI2cDisplay::twiStart(uint8_t addrWrite) {
  TWCR = (1 << TWINT) | (1 << TWSTA) | (1 << TWEN);
  if (!waitTwint()) return false;
  uint8_t st = TWSR & 0xF8;
  if (st != 0x08 && st != 0x10) return false;

  TWDR = addrWrite;
  TWCR = (1 << TWINT) | (1 << TWEN);
  if (!waitTwint()) return false;
  st = TWSR & 0xF8;
  return (st == 0x18); // SLA+W ACK received
}

bool OledI2cDisplay::twiWrite(uint8_t data) {
  TWDR = data;
  TWCR = (1 << TWINT) | (1 << TWEN);
  if (!waitTwint()) return false;
  return ((TWSR & 0xF8) == 0x28); // Data ACK received
}

void OledI2cDisplay::twiStop() {
  TWCR = (1 << TWINT) | (1 << TWSTO) | (1 << TWEN);
  waitTwsto();
}

bool OledI2cDisplay::sendCommand(uint8_t cmd) {
  if (!twiStart((OLED_I2C_ADDR << 1) | 0)) {
    twiStop();
    return false;
  }
  bool ok = twiWrite(0x00) && twiWrite(cmd);
  twiStop();
  return ok;
}

bool OledI2cDisplay::sendCommandList(const uint8_t *cmds, uint8_t len) {
  if (!twiStart((OLED_I2C_ADDR << 1) | 0)) {
    twiStop();
    return false;
  }
  bool ok = twiWrite(0x00);
  for (uint8_t i = 0; i < len && ok; ++i) {
    ok = twiWrite(pgm_read_byte(&cmds[i]));
  }
  twiStop();
  return ok;
}

bool OledI2cDisplay::begin() {
  delay(40); // Allow OLED boost cap to stabilize at boot
  twiInit(true);
  if (!sendCommandList(INIT_CMDS, sizeof(INIT_CMDS))) {
    // Automatic safe fallback to 400 kHz
    twiInit(false);
    if (!sendCommandList(INIT_CMDS, sizeof(INIT_CMDS))) {
      return false;
    }
  }
  clear();
  flush();
  return true;
}

void OledI2cDisplay::setType(OledDriverType type) {
  m_type = type;
  // SSD1306 uses Horizontal Addressing (0x00) for single-burst 1024B flush;
  // SH1106 requires Page Addressing (0x02) with 2-column offset.
  sendCommand(0x20);
  sendCommand(type == OLED_SSD1306 ? 0x00 : 0x02);
}

void OledI2cDisplay::setFlip(bool flip) {
  sendCommand(flip ? 0xA0 : 0xA1);
  sendCommand(flip ? 0xC0 : 0xC8);
}

void OledI2cDisplay::setContrast(uint8_t val) {
  sendCommand(0x81);
  sendCommand(val);
}

void OledI2cDisplay::clear() {
  memset(m_fb, 0, OLED_FB_SIZE);
}

void OledI2cDisplay::flush() {
  if (m_type == OLED_SSD1306) {
    // Fast single-burst transfer over Horizontal Addressing Mode
    static const uint8_t WIN_CMDS[] PROGMEM = {
      0x20, 0x00,       // Horizontal addressing
      0x21, 0x00, 0x7F, // Column 0..127
      0x22, 0x00, 0x07  // Page 0..7
    };
    if (!sendCommandList(WIN_CMDS, sizeof(WIN_CMDS))) {
      twiRecoverAndFallback();
      return;
    }
    if (!twiStart((OLED_I2C_ADDR << 1) | 0) || !twiWrite(0x40)) {
      twiRecoverAndFallback();
      return;
    }
    for (uint16_t i = 0; i < OLED_FB_SIZE; ++i) {
      if (!twiWrite(m_fb[i])) {
        twiRecoverAndFallback();
        return;
      }
    }
    twiStop();
    return;
  }

  // SH1106: Page addressing with 2-column hardware offset
  const uint8_t colOffset = 2;
  for (uint8_t page = 0; page < 8; ++page) {
    if (!twiStart((OLED_I2C_ADDR << 1) | 0)) {
      twiRecoverAndFallback();
      return;
    }
    bool ok = twiWrite(0x00) &&
              twiWrite((uint8_t)(0xB0 | page)) &&
              twiWrite((uint8_t)(0x00 | (colOffset & 0x0F))) &&
              twiWrite((uint8_t)(0x10 | (colOffset >> 4)));
    twiStop();
    if (!ok) {
      twiRecoverAndFallback();
      return;
    }

    if (!twiStart((OLED_I2C_ADDR << 1) | 0) || !twiWrite(0x40)) {
      twiRecoverAndFallback();
      return;
    }

    const uint8_t *row = &m_fb[(uint16_t)page * OLED_WIDTH];
    for (uint8_t x = 0; x < OLED_WIDTH; ++x) {
      if (!twiWrite(row[x])) {
        twiRecoverAndFallback();
        return;
      }
    }
    twiStop();
  }
}

void OledI2cDisplay::setPixel(int16_t x, int16_t y, Color1Bit c) {
  if ((uint16_t)x >= OLED_WIDTH || (uint16_t)y >= OLED_HEIGHT) return;
  uint16_t idx = ((uint16_t)(y >> 3) * OLED_WIDTH) + (uint16_t)x;
  uint8_t mask = (uint8_t)(1U << (y & 7));
  if (c == COL_WHITE) m_fb[idx] |= mask;
  else if (c == COL_BLACK) m_fb[idx] &= (uint8_t)~mask;
  else m_fb[idx] ^= mask;
}

void OledI2cDisplay::drawHLine(int16_t x, int16_t y, int16_t w, Color1Bit c) {
  if (y < 0 || y >= OLED_HEIGHT || w <= 0) return;
  if (x < 0) { w += x; x = 0; }
  if (x + w > OLED_WIDTH) w = OLED_WIDTH - x;
  if (w <= 0) return;

  uint16_t idx = ((uint16_t)(y >> 3) * OLED_WIDTH) + (uint16_t)x;
  uint8_t mask = (uint8_t)(1U << (y & 7));
  if (c == COL_WHITE) {
    for (int16_t i = 0; i < w; ++i) m_fb[idx + i] |= mask;
  } else if (c == COL_BLACK) {
    uint8_t inv = (uint8_t)~mask;
    for (int16_t i = 0; i < w; ++i) m_fb[idx + i] &= inv;
  } else {
    for (int16_t i = 0; i < w; ++i) m_fb[idx + i] ^= mask;
  }
}

void OledI2cDisplay::drawVLine(int16_t x, int16_t y, int16_t h, Color1Bit c) {
  if (x < 0 || x >= OLED_WIDTH || h <= 0) return;
  if (y < 0) { h += y; y = 0; }
  if (y + h > OLED_HEIGHT) h = OLED_HEIGHT - y;
  if (h <= 0) return;
  drawVSegment((uint8_t)x, (uint8_t)y, (uint8_t)(y + h - 1), c);
}

void OledI2cDisplay::drawVSegment(uint8_t x, uint8_t y0, uint8_t y1, Color1Bit c) {
  if (x >= OLED_WIDTH) return;
  if (y0 > y1) { uint8_t t = y0; y0 = y1; y1 = t; }
  if (y0 >= OLED_HEIGHT) return;
  if (y1 >= OLED_HEIGHT) y1 = OLED_HEIGHT - 1;

  uint8_t p0 = y0 >> 3;
  uint8_t p1 = y1 >> 3;
  uint8_t b0 = y0 & 7;
  uint8_t b1 = y1 & 7;

  for (uint8_t p = p0; p <= p1; ++p) {
    uint8_t mask = 0xFF;
    if (p == p0) mask &= (uint8_t)(0xFF << b0);
    if (p == p1) mask &= (uint8_t)(0xFF >> (7 - b1));
    uint16_t idx = (uint16_t)p * OLED_WIDTH + x;
    if (c == COL_WHITE) m_fb[idx] |= mask;
    else if (c == COL_BLACK) m_fb[idx] &= (uint8_t)~mask;
    else m_fb[idx] ^= mask;
  }
}

void OledI2cDisplay::drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, Color1Bit c) {
  if (x0 == x1) { drawVLine(x0, y0 < y1 ? y0 : y1, abs(y1 - y0) + 1, c); return; }
  if (y0 == y1) { drawHLine(x0 < x1 ? x0 : x1, y0, abs(x1 - x0) + 1, c); return; }

  int16_t dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int16_t dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int16_t err = dx + dy;
  while (true) {
    setPixel(x0, y0, c);
    if (x0 == x1 && y0 == y1) break;
    int16_t e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

void OledI2cDisplay::drawRect(int16_t x, int16_t y, int16_t w, int16_t h, Color1Bit c) {
  if (w <= 0 || h <= 0) return;
  drawHLine(x, y, w, c);
  drawHLine(x, y + h - 1, w, c);
  drawVLine(x, y, h, c);
  drawVLine(x + w - 1, y, h, c);
}

void OledI2cDisplay::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, Color1Bit c) {
  if (w <= 0 || h <= 0) return;
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > OLED_WIDTH) w = OLED_WIDTH - x;
  if (y + h > OLED_HEIGHT) h = OLED_HEIGHT - y;
  if (w <= 0 || h <= 0) return;

  uint8_t yEnd = (uint8_t)(y + h - 1);
  for (int16_t cx = x; cx < x + w; ++cx) {
    drawVSegment((uint8_t)cx, (uint8_t)y, yEnd, c);
  }
}

void OledI2cDisplay::drawRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, Color1Bit c) {
  // Crisp 2px-chamfered Material pill border (ideal for small 128x64 OLEDs)
  if (w < 4 || h < 4) { drawRect(x, y, w, h, c); return; }
  drawHLine(x + 1, y, w - 2, c);
  drawHLine(x + 1, y + h - 1, w - 2, c);
  drawVLine(x, y + 1, h - 2, c);
  drawVLine(x + w - 1, y + 1, h - 2, c);
}

void OledI2cDisplay::fillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, Color1Bit c) {
  if (w < 4 || h < 4) { fillRect(x, y, w, h, c); return; }
  drawHLine(x + 1, y, w - 2, c);
  fillRect(x, y + 1, w, h - 2, c);
  drawHLine(x + 1, y + h - 1, w - 2, c);
}

void OledI2cDisplay::drawDottedHLine(int16_t x, int16_t y, int16_t w, uint8_t step) {
  if (y < 0 || y >= OLED_HEIGHT || w <= 0) return;
  for (int16_t cx = x; cx < x + w; cx += step) {
    setPixel(cx, y, COL_WHITE);
  }
}
