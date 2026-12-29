#pragma once
#include <Arduino.h>

#define DEFAULT_MIN_PULSE_WIDTH 1000
#define DEFAULT_MAX_PULSE_WIDTH 2000
#define DEFAULT_NEUTRAL_PULSE_WIDTH 1500

class Servo {
 public:
  ~Servo() { detach(); }
  int attach(pin_size_t pin) { return attach(pin, DEFAULT_MIN_PULSE_WIDTH, DEFAULT_MAX_PULSE_WIDTH); }
  int attach(pin_size_t pin, int min, int max) { return attach(pin, min, max, DEFAULT_NEUTRAL_PULSE_WIDTH); }
  int attach(pin_size_t pin, int min, int max, int value);
  void detach();
  void write(int value); // under 200 is an angle, otherwise a pulse in microseconds
  void writeMicroseconds(int us);
  int read() { return map(us_, min_, max_, 0, 180); }
  int readMicroseconds() { return us_; }
  bool attached() { return on_; }

 private:
  pin_size_t pin_ = 0;
  int min_ = DEFAULT_MIN_PULSE_WIDTH, max_ = DEFAULT_MAX_PULSE_WIDTH, us_ = DEFAULT_NEUTRAL_PULSE_WIDTH;
  bool on_ = false;
};
