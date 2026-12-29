// Infrared. Whole codes go from one side to the other, not the single flashes they are made of.
#pragma once
#include <Arduino.h>

enum decode_type_t { UNKNOWN = 0, PULSE_WIDTH, PULSE_DISTANCE, NEC = 8 };
#define IRDATA_FLAGS_EMPTY 0x00
#define IRDATA_FLAGS_IS_REPEAT 0x01
#define IRDATA_FLAGS_WAS_OVERFLOW 0x40
typedef uint32_t IRRawDataType;

struct IRData {
  decode_type_t protocol;
  uint16_t address, command, extra, numberOfBits;
  uint8_t flags;
  uint_fast8_t rawlen;
  IRRawDataType decodedRawData;
};

class IRrecv {
 public:
  void begin(uint_fast8_t pin, bool = false) { pin_ = pin; on_ = true; resume(); }
  bool decode() { return have_; }
  void resume() { have_ = false; }
  void stopTimer() { on_ = false; }
  void restartTimer() { on_ = true; }
  void stop() { on_ = false; }
  void start() { on_ = true; }
  IRData decodedIRData;

  void arrive(uint16_t address, uint8_t command); // called by the simulator

 private:
  uint_fast8_t pin_ = 0;
  bool on_ = false, have_ = false;
  uint16_t lastAddress_ = 0;
  uint8_t lastCommand_ = 0;
  unsigned long lastTime_ = 0;
};
extern IRrecv IrReceiver;

class IRsend {
 public:
  void begin(uint_fast8_t pin) { pin_ = pin; }
  void sendNEC(uint16_t address, uint16_t command, int_fast8_t repeats);

 private:
  uint_fast8_t pin_ = 0;
};
extern IRsend IrSender;
