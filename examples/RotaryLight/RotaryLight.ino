/*  RotaryLight.ino

    Purpose:
      Some basic bit shifting math. Writing out to the "regular" 8 LEDs on the board.
      Reading from the rotary encoder's twists and button press.
      Butten event logic.

    What it does:
      This example lights up one of the 8 shift-driven LEDs when the rotary encoder is pressed.
      Turning the rotary encoder moves the light

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      None
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;
uint8_t whichLed;
volatile bool showLed;

void setup() {
  g_pps.begin();

  whichLed = 0;
  showLed = false;

  g_pps.setRotaryEncoderButtonInterrupt(flipShow, BUTTON_CHANGED);

  g_pps.oledPrintln(F("Turn the knob to change the light. Press the knob to see the light."));
  g_pps.oledDisplay();
}

void loop() {
  int rotaryValue = g_pps.rotaryRead();

  if (rotaryValue < 0) {
    rotaryValue += 8;
    g_pps.rotaryWrite(rotaryValue);
  }
  whichLed = rotaryValue % 8;

  if (showLed)
    g_pps.shiftLedWrite(1 << whichLed);
  else
    g_pps.shiftClear();
}

void flipShow() {
  showLed = !showLed;
}
