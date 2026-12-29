// The temperature sensor's one wire bus. See DallasTemperature.h.
#pragma once
#include <Arduino.h>

class OneWire {
 public:
  explicit OneWire(uint8_t pin) : pin(pin) {}
  const uint8_t pin;
};
