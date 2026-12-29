// Nothing on the board uses SPI. This is only here because the OLED library asks for it.
#pragma once
#include <Arduino.h>

class SPISettings {
 public:
  SPISettings() {}
  SPISettings(uint32_t, uint8_t, uint8_t) {}
};
#define SPI_MODE0 0
#define SPI_HAS_TRANSACTION 1

class SPIClass {
 public:
  void begin() {}
  void end() {}
  uint8_t transfer(uint8_t) { return 0; }
  void beginTransaction(SPISettings) {}
  void endTransaction() {}
};
extern SPIClass SPI;
