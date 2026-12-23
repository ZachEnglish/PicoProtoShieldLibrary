/*  LightSensingLights.ino

    Purpose:
      Read from the analog light sensor. Some basic bit shifting math. Writing
      out to the "regular" 8 LEDs on the board.

    What it does:
      This example uses the 8 regular LEDs (fed from the shift registors) to
      indicate the level of light coming in from the light sensor. Should go
      from the leftmost LED in darkness to the rightmost LED in very bright
      light.

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      The light sensor only works when jumper JP1 is set to LT (light).
      It shares a pin with pot 3 and the microphone.
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;

void setup() {
  g_pps.begin();
}

void loop() {
  float lightLevel =  g_pps.lightMeterRead();
  byte whichBit = lightLevel * 8.0f / BOARD_VOLTAGE;

  if (whichBit > 7) //the very brightest reading would land just past the last LED
    whichBit = 7;

  g_pps.shiftLedWrite(1 << whichBit);
}
