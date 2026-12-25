/*  AnalogToRGB.ino

    Purpose:
      Show how to read from the analog potentiometers and how to set the
      RGB pixels all to one color.

    What it does:
      This example uses the 3 potentiometers to set the red, green, and blue
      values of the 8 RGB LEDs. They should update in real time.

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      Pot 2 only works when jumper JP3 is set to POT2. It shares a pin with the
      microphone. Pot 3 only works when jumper JP1 is set to POT3. It shares a
      pin with the light sensor.
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;

void setup() {
  g_pps.begin();
}

void loop() {
  g_pps.rgbSetPixelsColor(
    g_pps.pot1Read()*VOLTAGE_TO_RGB,
    g_pps.pot2Read()*VOLTAGE_TO_RGB,
    g_pps.pot3Read()*VOLTAGE_TO_RGB);
  g_pps.rgbShow();
}
