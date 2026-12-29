// Answers for the DS18B20 temperature sensor, as slowly as the real one does.
#pragma once
#include <OneWire.h>

#define DEVICE_DISCONNECTED_C -127
#define DEVICE_DISCONNECTED_F -196.6
typedef uint8_t DeviceAddress[8];

class DallasTemperature {
 public:
  explicit DallasTemperature(OneWire *wire) : wire_(wire) {}
  void begin();
  uint8_t getDeviceCount() { return found_ ? 1 : 0; }
  void setResolution(uint8_t bits) { bits_ = constrain(bits, 9, 12); }
  uint8_t getResolution() { return bits_; }
  void setWaitForConversion(bool wait) { wait_ = wait; }
  bool isConversionComplete() { return millis() - started_ >= conversionTime(); }
  void requestTemperatures();
  float getTempCByIndex(uint8_t index);
  float getTempFByIndex(uint8_t index) { return toFahrenheit(getTempCByIndex(index)); }
  static float toFahrenheit(float c) { return c * 1.8f + 32; }

 private:
  unsigned long conversionTime() { return 750 >> (12 - bits_); }
  OneWire *wire_;
  uint8_t bits_ = 12;
  bool found_ = false, wait_ = true;
  unsigned long started_ = 0;
  float reading_ = 85; // what the real sensor says before its first measurement
};
