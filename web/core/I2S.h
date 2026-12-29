// Digital sound for the speaker amplifier.
#pragma once
#include <Arduino.h>

class I2S : public Stream {
 public:
  explicit I2S(PinMode = OUTPUT, pin_size_t bclk = 26, pin_size_t data = 28) : bclk_(bclk), data_(data) {}
  ~I2S() { end(); }
  bool setBCLK(pin_size_t pin) { bclk_ = pin; return true; }
  bool setDATA(pin_size_t pin) { data_ = pin; return true; }
  bool setBitsPerSample(int bits) { return bits == 16; } // the only size this simulator knows
  bool setBuffers(size_t buffers, size_t words, int32_t = 0);
  bool setFrequency(int hz) { rate_ = hz; return true; }
  bool begin(long hz) { rate_ = hz; return begin(); }
  bool begin();
  bool end();
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  size_t write(uint8_t s) override { return write((int16_t)s); }
  size_t write(int16_t sample); // one side at a time, left first
  size_t write(const uint8_t *data, size_t bytes) override;
  size_t write16(int16_t left, int16_t right);
  int availableForWrite() override { return (size_ - used_) * 4; }
  void onTransmit(void (*callback)()) { callback_ = callback; }

  void playBlock(); // called by the simulator whenever a block has been played
  uint64_t blockTime() const { return 1000000000ull * block_ / rate_; }

 private:
  pin_size_t bclk_, data_;
  int rate_ = 48000, block_ = 64, size_ = 256, used_ = 0, first_ = 0;
  int16_t (*ring_)[2] = nullptr;
  int16_t left_ = 0;
  bool haveLeft_ = false, on_ = false;
  void (*callback_)() = nullptr;
};
