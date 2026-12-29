#include "PicoProtoShield.h"

#define NO_LED_FEEDBACK_CODE //don't blink the Pico's own LED for every code
#include <IRremote.hpp> //for infrared codes. This has to be included in only one file

#define IR_GAP 10          //milliseconds of quiet after a code, so receivers can tell where it ended
#define IR_SHORTEST_CODE 8 //anything with fewer flashes than this only means "the button is still held"
#define IR_FEWEST_BITS 16  //for codes from unknown kinds of remotes. Less than this is probably noise

static bool s_irListening = false;

static void startListening(byte pin) {
  if(!s_irListening) {
    IrReceiver.begin(pin);
    pinMode(pin, INPUT_PULLUP); //reads as "nothing received" if the jumper cap is missing
    s_irListening = true;
  }
}

bool PicoProtoShield::irReceived(){
  if(!(m_features & FEATURE_IR_RX))
    return false;
  startListening(getPin(INDEX_PIN_IR_RX));

  if(!IrReceiver.decode())
    return false;
  IRData data = IrReceiver.decodedIRData;
  IrReceiver.resume(); //ready for the next one

  if(data.protocol == UNKNOWN || (data.flags & IRDATA_FLAGS_WAS_OVERFLOW) || data.rawlen < IR_SHORTEST_CODE)
    return false;

  if(data.protocol == PULSE_DISTANCE || data.protocol == PULSE_WIDTH) {
    //Not a kind of remote we know, but the code can still be told apart from others
    if(data.numberOfBits < IR_FEWEST_BITS)
      return false;
    data.address = data.decodedRawData >> 16;
    data.command = data.decodedRawData;
  }

  //Many remotes send the same code over and over while a button is held. Only count the first one.
  if((data.flags & IRDATA_FLAGS_IS_REPEAT) && data.address == m_irAddress && data.command == m_irCommand)
    return false;

  m_irAddress = data.address;
  m_irCommand = data.command;
  return true;
}

void PicoProtoShield::irSend(uint16_t address, uint8_t command, bool hearMyself){
  if(!(m_features & FEATURE_IR_TX))
    return;
  if(hearMyself && !s_irListening) {
    startListening(getPin(INDEX_PIN_IR_RX));
    delay(IR_GAP); //it needs a moment of quiet before the first code
  }

  //The receiver is right beside the LED, so it has to cover its ears
  bool coverEars = s_irListening && !hearMyself;
  if(coverEars)
    IrReceiver.stopTimer();

  IrSender.begin(getPin(INDEX_PIN_IR_TX));
  IrSender.sendNEC(address, command, 0);
  delay(IR_GAP);

  if(coverEars)
    IrReceiver.restartTimer();
}
