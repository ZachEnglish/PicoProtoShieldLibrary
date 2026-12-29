// Saved settings. commit() hands them to the page, which keeps them in the browser.
#pragma once
#include <Arduino.h>

class EEPROMClass {
 public:
  void begin(size_t size);
  bool commit();
  bool end() { return commit(); }
  uint8_t read(int at) { return at >= 0 && at < (int)size_ ? data_[at] : 0; }
  void write(int at, uint8_t value) { if (at >= 0 && at < (int)size_) data_[at] = value; }
  void update(int at, uint8_t value) { write(at, value); }
  uint8_t &operator[](int at) { return data_[at & 4095]; }
  size_t length() { return size_; }
  template <class T> T &get(int at, T &value) {
    if (at >= 0 && at + sizeof(T) <= size_) memcpy((void *)&value, data_ + at, sizeof(T));
    return value;
  }
  template <class T> const T &put(int at, const T &value) {
    if (at >= 0 && at + sizeof(T) <= size_) memcpy(data_ + at, (const void *)&value, sizeof(T));
    return value;
  }

 private:
  size_t size_ = 0;
  uint8_t data_[4096];
};
extern EEPROMClass EEPROM;
