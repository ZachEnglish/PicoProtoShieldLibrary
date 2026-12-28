/*  ButtonPiano.ino

    Purpose:
      Learn how to play a note on the speaker, and how to choose between several
      things with if and else.

    What it does:
      Each of the four buttons plays a note for as long as it is held down.

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      The speaker plays one note at a time. If two buttons are held, the one that
      comes first in the code wins.
      Try changing the notes! They are named after piano keys, like NOTE_C4. An S
      means sharp, like NOTE_FS4.
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;

void setup() {
  g_pps.begin();
  g_pps.oledPrintln(F("Press a button to play a note"));
  g_pps.oledDisplay();
}

void loop() {
  if (g_pps.buttonLeftPressed())
    g_pps.speakerTone(NOTE_C4);
  else if (g_pps.buttonDownPressed())
    g_pps.speakerTone(NOTE_D4);
  else if (g_pps.buttonUpPressed())
    g_pps.speakerTone(NOTE_E4);
  else if (g_pps.buttonRightPressed())
    g_pps.speakerTone(NOTE_G4);
  else
    g_pps.speakerStop();
}
