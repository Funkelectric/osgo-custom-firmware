#pragma once
#include "../config.h"
#include <stdint.h>

enum Color1Bit : uint8_t {
  COL_BLACK  = 0,
  COL_WHITE  = 1,
  COL_INVERT = 2
};

// Concrete I2C OLED driver (SSD1306 / SH1106) using direct AVR TWI (no Wire.h RAM overhead).
// Non-virtual methods keep the 40-byte vtable out of ATmega328P SRAM and avoid icall in tight loops.
// Future V2 SPI color drivers can implement the same method interface behind a compile-time alias.
class OledI2cDisplay {
public:
  bool begin();
  void setType(OledDriverType type);
  void setFlip(bool flip);
  void setContrast(uint8_t val);
  void clear();
  void flush();

  void setPixel(int16_t x, int16_t y, Color1Bit c = COL_WHITE);
  void drawHLine(int16_t x, int16_t y, int16_t w, Color1Bit c = COL_WHITE);
  void drawVLine(int16_t x, int16_t y, int16_t h, Color1Bit c = COL_WHITE);
  void drawVSegment(uint8_t x, uint8_t y0, uint8_t y1, Color1Bit c = COL_WHITE);
  void drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, Color1Bit c = COL_WHITE);
  void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, Color1Bit c = COL_WHITE);
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, Color1Bit c = COL_WHITE);
  void drawRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, Color1Bit c = COL_WHITE);
  void fillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, Color1Bit c = COL_WHITE);
  void drawDottedHLine(int16_t x, int16_t y, int16_t w, uint8_t step = 3);

  uint8_t *buffer() { return m_fb; }
  bool is800kHz() const { return m_fastClock; }

private:
  uint8_t m_fb[OLED_FB_SIZE];
  OledDriverType m_type = OLED_SSD1306;
  bool m_fastClock = true;

  void twiInit(bool fast800k);
  bool twiStart(uint8_t addrWrite);
  bool twiWrite(uint8_t data);
  void twiStop();
  void twiRecoverAndFallback();
  bool sendCommand(uint8_t cmd);
  bool sendCommandList(const uint8_t *cmds, uint8_t len);
};

extern OledI2cDisplay g_display;
