/*  ClapLights.ino

    Purpose:
      Show how to react to a sound from the microphone.

    What it does:
      Clap once to turn the RGB LEDs on. Clap again to turn them off.

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      The microphone only works when jumper JP1 is set to MIC. It shares a pin
      with pot 3 and the light sensor.
      If it misses claps or hears ones that aren't there, adjust the MIC_CLAP values
      in PicoProtoShield.h.
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;

bool g_lightsOn = false;

void setup() {
  g_pps.begin();
}

void loop() {
  g_pps.micUpdate(); //listen for a moment

  if (g_pps.micHeardClap()) {
    g_lightsOn = !g_lightsOn;

    if (g_lightsOn)
      g_pps.rgbSetPixelsColor(255, 255, 255);
    else
      g_pps.rgbSetPixelsColor(0, 0, 0);
    g_pps.rgbShow();
  }
}
