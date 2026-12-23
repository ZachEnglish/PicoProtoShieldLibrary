/*  ShowButtonPress.ino

    Purpose:
      Direct reading of the button state (not event driven). Simple OLED text.

    What it does:
      This example displays the state of the UP button on the OLED display.

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      None
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;


void setup() {
  g_pps.begin();
}

void loop() {
  g_pps.oledClear();

  g_pps.oledPrintln(F("Up button is: "));
  if (g_pps.buttonUpPressed()) {
    g_pps.oledPrintln(F("Pressed"));
  } else {
    g_pps.oledPrintln(F("Not pressed"));
  }

  g_pps.oledDisplay();
}
