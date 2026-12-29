// Stands in for the Pico's Arduino core. String, Print and Stream are Arduino's own code. Everything that
// would touch the chip is in board.cpp, where it works on a pretend board instead.
#pragma once

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <cmath>

#include "api/ArduinoAPI.h"
#include "api/itoa.h"
#include "api/HardwareSerial.h"

#undef abs
#undef round
using std::abs;
using std::round;

#define F_CPU 150000000L
#define LED_BUILTIN 25
#define A0 26
#define A1 27
#define A2 28
#define NOT_AN_INTERRUPT (-1)
#define digitalPinToInterrupt(pin) (pin)
#define digitalPinToPort(pin) (0)
#define digitalPinToBitMask(pin) (1UL << (pin))
#define __not_in_flash_func(name) name
#define __time_critical_func(name) name
#ifndef FPSTR
#define FPSTR (const char *)
#endif

extern "C" {
void interrupts();
void noInterrupts();
void analogReadResolution(int bits);
void analogWriteFreq(uint32_t freq);
void analogWriteRange(uint32_t range);
void analogWriteResolution(int bits);
uint32_t save_and_disable_interrupts();
void restore_interrupts(uint32_t state);
uint32_t time_us_32();
uint64_t time_us_64();
}
float analogReadTemp(float vref = 3.3f);

inline void delay(int ms) { delay((unsigned long)max(ms, 0)); }

// Serial is the USB cable to the computer. Serial1 is the board's serial socket.
class SimSerial : public arduino::HardwareSerial {
 public:
  explicit SimSerial(int port) : port_(port), on_(!port) {} // the Pico's core starts Serial by itself
  void begin(unsigned long baud = 115200) override;
  void begin(unsigned long baud, uint16_t) override { begin(baud); }
  void end() override { on_ = false; }
  bool setTX(pin_size_t) { return true; }
  bool setRX(pin_size_t) { return true; }
  bool setFIFOSize(size_t) { return true; }
  int available() override;
  int read() override;
  int peek() override;
  void flush() override {}
  size_t write(uint8_t c) override;
  int availableForWrite() override { return 32; }
  using Print::write;
  size_t printf(const char *format, ...) __attribute__((format(printf, 2, 3)));
  operator bool() override { return on_; }

  void arrive(uint8_t c, uint32_t baud); // called by the simulator

 private:
  int port_;
  bool on_;
  uint32_t baud_ = 115200;
  uint8_t waiting_[256];
  uint8_t head_ = 0, tail_ = 0;
};
extern SimSerial Serial, Serial1;

class RP2040 {
 public:
  uint32_t hwrand32();
  int getFreeHeap() { return 400 * 1024; }
  int getTotalHeap() { return 512 * 1024; }
  int cpuid() { return 0; }
  uint32_t f_cpu() { return F_CPU; }
  void idleOtherCore() {}
  void resumeOtherCore() {}
};
extern RP2040 rp2040;

using namespace arduino;
