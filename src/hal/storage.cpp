#include "storage.h"
#include <Arduino.h>
#include <avr/eeprom.h>

namespace {
// 16-slot wear-leveling ring in the first 256 bytes of ATmega328P's 1KB EEPROM
constexpr uint16_t SLOT_SIZE = 16;
constexpr uint16_t SLOT_COUNT = 16;
constexpr uint8_t  MAGIC_BYTE = 0xA7;
constexpr uint8_t  SCHEMA_VER = 2;

struct EepromRecord {
  uint8_t magic;
  uint8_t version;
  uint8_t seq;
  AppSettings cfg;
  uint8_t checksum;
  uint8_t pad[16 - 4 - sizeof(AppSettings)];
};

static_assert(sizeof(EepromRecord) <= SLOT_SIZE, "EepromRecord exceeds slot size");

bool s_dirty = false;
uint32_t s_dirtyAtMs = 0;
uint8_t s_lastSeq = 0;
uint8_t s_lastSlot = 0;

uint8_t computeChecksum(const EepromRecord &rec) {
  uint8_t c = rec.magic ^ rec.version ^ rec.seq ^ 0x5A;
  const uint8_t *p = reinterpret_cast<const uint8_t *>(&rec.cfg);
  for (uint8_t i = 0; i < sizeof(AppSettings); ++i) {
    c = (uint8_t)((c << 1) | (c >> 7)) ^ p[i];
  }
  return c;
}

void sanitize(AppSettings &cfg) {
  if (cfg.mode > MODE_BOT)  cfg.mode = MODE_SCOPE;
  if (cfg.scopeTimeIdx > 7) cfg.scopeTimeIdx = 3; // 2.0ms default
  if (cfg.rollTimeIdx > 5)  cfg.rollTimeIdx = 3;  // 0.5s/div default
  if (cfg.fftSpanIdx > 2)   cfg.fftSpanIdx = 0;   // 20 kHz default
  if (cfg.clkDivIdx > 3)    cfg.clkDivIdx = 0;    // x1 default
  if (cfg.visSensIdx > 2)   cfg.visSensIdx = 1;   // 2x default
  if (cfg.hudMode > HUD_OFF) cfg.hudMode = HUD_AUTO;
  cfg.trigFalling = cfg.trigFalling ? 1 : 0;
  cfg.trigMode = (cfg.trigMode <= (uint8_t)TRIG_NORMAL) ? cfg.trigMode : (uint8_t)TRIG_AUTO;
  cfg.oledType = (cfg.oledType <= (uint8_t)OLED_SH1106) ? cfg.oledType : (uint8_t)OLED_SSD1306;
  cfg.adcRef   = (cfg.adcRef <= (uint8_t)ADC_REF_5V0) ? cfg.adcRef : (uint8_t)ADC_REF_1V1;
  cfg.flipScreen = cfg.flipScreen ? 1 : 0;
  if (cfg.zeroOffset < -32 || cfg.zeroOffset > 32) cfg.zeroOffset = 0;
}
} // namespace

void Storage::loadDefaults(AppSettings &cfg) {
  cfg.mode         = MODE_SCOPE;
  cfg.scopeTimeIdx = 3; // 2.0ms
  cfg.rollTimeIdx  = 3; // 0.5s/div
  cfg.fftSpanIdx   = 0; // 20 kHz
  cfg.clkDivIdx    = 0; // x1
  cfg.visSensIdx   = 1; // 2x
  cfg.hudMode      = HUD_AUTO;
  cfg.trigFalling  = 0;
  cfg.trigMode     = TRIG_AUTO;
  cfg.oledType     = OLED_SSD1306;
  cfg.adcRef       = ADC_REF_1V1;
  cfg.flipScreen   = 0;
  cfg.zeroOffset   = 0;
}

void Storage::load(AppSettings &cfg) {
  loadDefaults(cfg);

  bool found = false;
  uint8_t bestSeq = 0;
  uint8_t bestSlot = 0;
  AppSettings bestCfg = cfg;

  for (uint8_t s = 0; s < SLOT_COUNT; ++s) {
    EepromRecord rec;
    eeprom_read_block(&rec, (const void *)(uintptr_t)(s * SLOT_SIZE), sizeof(EepromRecord));
    if (rec.magic == MAGIC_BYTE && rec.version == SCHEMA_VER &&
        rec.checksum == computeChecksum(rec)) {
      if (!found || (int8_t)(rec.seq - bestSeq) > 0) {
        found = true;
        bestSeq = rec.seq;
        bestSlot = s;
        bestCfg = rec.cfg;
      }
    }
  }

  if (found) {
    cfg = bestCfg;
    sanitize(cfg);
    s_lastSeq = bestSeq;
    s_lastSlot = bestSlot;
  } else {
    s_lastSeq = 0;
    s_lastSlot = SLOT_COUNT - 1;
  }
}

void Storage::markDirty() {
  s_dirty = true;
  s_dirtyAtMs = millis();
}

void Storage::service(const AppSettings &cfg) {
  if (!s_dirty) return;
  if ((millis() - s_dirtyAtMs) >= EEPROM_SAVE_DELAY_MS) {
    saveNow(cfg);
  }
}

void Storage::saveNow(const AppSettings &cfg) {
  s_dirty = false;
  uint8_t nextSlot = (uint8_t)((s_lastSlot + 1) % SLOT_COUNT);
  uint8_t nextSeq  = (uint8_t)(s_lastSeq + 1);

  EepromRecord rec{};
  rec.magic   = MAGIC_BYTE;
  rec.version = SCHEMA_VER;
  rec.seq     = nextSeq;
  rec.cfg     = cfg;
  sanitize(rec.cfg);
  rec.checksum = computeChecksum(rec);

  eeprom_update_block(&rec, (void *)(uintptr_t)(nextSlot * SLOT_SIZE), sizeof(EepromRecord));

  s_lastSlot = nextSlot;
  s_lastSeq  = nextSeq;
}
