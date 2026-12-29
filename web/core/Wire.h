// The I2C bus. The parts on it are in board.cpp.
#pragma once
#include <Arduino.h>

class TwoWire : public Stream {
 public:
  bool setSDA(pin_size_t pin) { sda_ = pin; return true; }
  bool setSCL(pin_size_t pin) { scl_ = pin; return true; }
  void setClock(uint32_t hz) { hz_ = hz; }
  void begin() { on_ = true; }
  void end() { on_ = false; }
  void beginTransmission(uint8_t address);
  uint8_t endTransmission(bool stop = true); // 0 is success, 2 is "nobody answered"
  size_t requestFrom(uint8_t address, size_t count, bool stop = true);
  int available() override { return got_ - at_; }
  int read() override { return at_ < got_ ? buffer_[at_++] : -1; }
  int peek() override { return at_ < got_ ? buffer_[at_] : -1; }
  size_t write(uint8_t b) override;
  size_t write(const uint8_t *data, size_t count) override;
  using Print::write;

 private:
  bool wired() const { return on_ && sda_ == 4 && scl_ == 5; }
  void takeTime(int bytes);

  pin_size_t sda_ = 4, scl_ = 5;
  uint32_t hz_ = 100000;
  bool on_ = false;
  uint8_t address_ = 0, buffer_[256];
  int count_ = 0, got_ = 0, at_ = 0;
};
extern TwoWire Wire;
