#pragma once
#include "../config.h"
#include <stdint.h>

enum Color1Bit : uint8_t {
  COL_BLACK  = 0,
  COL_WHITE  = 1,
  COL_INVERT = 2
};

// Hardware abstraction layer for display drivers (allows future V2 SPI color OLED swap)
class DisplayDriver {
public:
  virtual ~DisplayDriver() {}
  virtual bool begin() = 0;
  virtual void setType(OledDriverType type) = 0;
  virtual void setFlip(bool flip) = 0;
  virtual void setContrast(uint8_t val) = 0;
  virtual void clear() = 0;
  virtual void flush() = 0;

  virtual void setPixel(int16_t x, int16_t y, Color1Bit c = COL_WHITE) = 0;
  virtual void drawHLine(int16_t x, int16_t y, int16_t w, Color1Bit c = COL_WHITE) = 0;
  virtual void drawVLine(int16_t x, int16_t y, int16_t h, Color1Bit c = COL_WHITE) = 0;
  virtual void drawVSegment(uint8_t x, uint8_t y0, uint8_t y1, Color1Bit c = COL_WHITE) = 0;
  virtual void drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, Color1Bit c = COL_WHITE) = 0;
  virtual void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, Color1Bit c = COL_WHITE) = 0;
  virtual void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, Color1Bit c = COL_WHITE) = 0;
  virtual void drawRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, Color1Bit c = COL_WHITE) = 0;
  virtual void fillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, Color1Bit c = COL_WHITE) = 0;
  virtual void drawDottedHLine(int16_t x, int16_t y, int16_t w, uint8_t step = 3) = 0;
};

class OledI2cDisplay : public DisplayDriver {
public:
  bool begin() override;
  void setType(OledDriverType type) override;
  void setFlip(bool flip) override;
  void setContrast(uint8_t val) override;
  void clear() override;
  void flush() override;

  void setPixel(int16_t x, int16_t y, Color1Bit c = COL_WHITE) override;
  void drawHLine(int16_t x, int16_t y, int16_t w, Color1Bit c = COL_WHITE) override;
  void drawVLine(int16_t x, int16_t y, int16_t h, Color1Bit c = COL_WHITE) override;
  void drawVSegment(uint8_t x, uint8_t y0, uint8_t y1, Color1Bit c = COL_WHITE) override;
  void drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, Color1Bit c = COL_WHITE) override;
  void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, Color1Bit c = COL_WHITE) override;
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, Color1Bit c = COL_WHITE) override;
  void drawRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, Color1Bit c = COL_WHITE) override;
  void fillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, Color1Bit c = COL_WHITE) override;
  void drawDottedHLine(int16_t x, int16_t y, int16_t w, uint8_t step = 3) override;

  uint8_t *buffer() { return m_fb; }
  bool is800kHz() const { return m_fastClock; }

private:
  uint8_t m_fb[OLED_FB_SIZE];
  OledDriverType m_type = OLED_SSD1306;
  bool m_flip = false;
  bool m_fastClock = true;

  void twiInit(bool fast800k);
  bool twiStart(uint8_t addrWrite);
  bool twiWrite(uint8_t data);
  void twiStop();
  bool sendCommand(uint8_t cmd);
  bool sendCommandList(const uint8_t *cmds, uint8_t len);
};

extern OledI2cDisplay g_display;
