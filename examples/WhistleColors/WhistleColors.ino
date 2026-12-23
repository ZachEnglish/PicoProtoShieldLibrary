/*  WhistleColors.ino

    Purpose:
      Show how to find the pitch of a sound, and how to turn a number from one
      range into another with map().

    What it does:
      Whistle to choose the color of the RGB LEDs. Slide from a low whistle to a
      high one to go through the rainbow. The OLED shows the pitch.

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      The microphone only works when jumper JP1 is set to MIC. It shares a pin
      with pot 3 and the light sensor.
      The OLED is only updated a few times a second, because the board can't listen
      while it is drawing.
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;

unsigned long g_lastDraw = 0;

void setup() {
  g_pps.begin();
  g_pps.oledPrintln(F("Whistle at me!"));
  g_pps.oledDisplay();
}

void loop() {
  g_pps.micUpdate(); //listen for a moment

  if (g_pps.micHearsWhistle()) {
    int pitch = g_pps.micGetTone();

    //500 Hz to 3000 Hz becomes red (0) to purple (55000) on the color wheel
    long hue = constrain(map(pitch, 500, 3000, 0, 55000), 0, 55000);
    g_pps.rgbSetPixelsColor(g_pps.rgbGetColorFromHsv(hue));
    g_pps.rgbShow();

    if (millis() - g_lastDraw > 250) {
      g_lastDraw = millis();
      g_pps.oledClear();
      g_pps.oledSetTextSize(2);
      g_pps.oledPrint(pitch);
      g_pps.oledPrintln(F(" Hz"));
      g_pps.oledDisplay();
    }
  }
}
