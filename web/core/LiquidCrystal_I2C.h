// An add-on LCD plugged into a 5 V I2C socket. The page only shows it when a sketch uses it.
#pragma once
#include <Arduino.h>

class LiquidCrystal_I2C : public Print {
 public:
  LiquidCrystal_I2C(uint8_t, uint8_t, uint8_t rows) : rows_(rows) {}
  void init();
  void begin() { init(); }
  void clear();
  void home() { setCursor(0, 0); }
  void setCursor(uint8_t column, uint8_t row);
  void backlight();
  void noBacklight();
  void display() {}
  void noDisplay() {}
  size_t write(uint8_t c) override;
  using Print::write;

 private:
  uint8_t rows_, column_ = 0, row_ = 0;
};
