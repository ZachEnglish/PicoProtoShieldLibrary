/*  CountTwistsMomentumOLED.ino

    Purpose:
      Show how to write values to the OLED display and read from the rotary
      encoder using momentum.

    What it does:
      Shows the current count from the rotary encoder on the OLED. Shows the
      state of the momentum setting. When momemtum is enabled, the value will
      increase faster if the encoder is twisted faster: it has momentum.

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      None
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;

void setup() {
  g_pps.begin();

  g_pps.setRotaryEncoderButtonInterrupt(changeMomemtum, BUTTON_PRESSED);
}

void loop() {
  g_pps.oledClear();
  if(g_pps.rotaryGetMomemtum()){
    g_pps.oledPrintln(F("Momemtum: On"));
  } else {
    g_pps.oledPrintln(F("Momemtum: Off"));
  }
  g_pps.oledPrint(F("Value: "));
  g_pps.oledPrint(g_pps.rotaryRead());
  g_pps.oledDisplay();
}

void changeMomemtum(){
  if(g_pps.rotaryGetMomemtum()){
    g_pps.rotaryDisableMomemtum();
  } else {
    g_pps.rotaryEnableMomemtum();
  }
}
