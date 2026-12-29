/*  BeatMaker.ino

    Purpose:
      Learn how to use the bits of a byte as 8 on/off switches, and how to do
      things at the right time without delay().

    What it does:
      Plays a loop of 8 steps, over and over. The 8 red LEDs are the steps: a lit
      LED plays a note, and a dark one is silent. The step that is playing now
      flips its LED for a moment.

      Twist the rotary knob to pick a step. The two digits show which one, 1 to 8.
      Press the right button to turn that step on or off.
      Press the down button to turn them all off.
      Pot 1 sets the speed.

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      Each step has its own note. Change the NOTES list to make other tunes.
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;

const int STEP_COUNT = 8;
const int NOTES[STEP_COUNT] = {NOTE_C4, NOTE_D4, NOTE_E4, NOTE_G4, NOTE_A4, NOTE_C5, NOTE_D5, NOTE_E5};
const int NOTE_LENGTH = 80; //milliseconds

byte g_pattern = 0b01010101; //one bit for each step: 1 plays and 0 is silent
int g_playing = 0;           //the step that is playing now
unsigned long g_lastStep = 0;
bool g_rightWasPressed = false;

void setup() {
  g_pps.begin();
  g_pps.oledPrintln(F("Twist: pick a step"));
  g_pps.oledPrintln(F("Right: turn it on/off"));
  g_pps.oledPrintln(F("Down:  clear"));
  g_pps.oledPrintln(F("Pot 1: speed"));
  g_pps.oledDisplay();
}

void loop() {
  //Pick a step. The knob can go below 0, so add STEP_COUNT to get back to 0-7.
  int selected = g_pps.rotaryRead() % STEP_COUNT;
  if (selected < 0)
    selected += STEP_COUNT;

  //Only do something at the moment the button goes down, not the whole time it is held
  bool rightIsPressed = g_pps.buttonRightPressed();
  if (rightIsPressed && !g_rightWasPressed) {
    g_pattern = g_pattern ^ (1 << selected); //^ flips just that one bit
    delay(20); //button contacts bounce for a moment, so let them settle
  }
  g_rightWasPressed = rightIsPressed;

  if (g_pps.buttonDownPressed())
    g_pattern = 0;

  //Is it time for the next step? Looking at the clock lets the knob and buttons work the whole time.
  unsigned long stepTime = 500 - g_pps.pot1Read() * 400 / BOARD_VOLTAGE; //100 is fast and 500 is slow
  if (millis() - g_lastStep >= stepTime) {
    g_lastStep = millis();
    g_playing = (g_playing + 1) % STEP_COUNT; //after the last step comes step 0 again
    if (g_pattern & (1 << g_playing)) //& checks just that one bit
      g_pps.speakerTone(NOTES[g_playing], NOTE_LENGTH);
  }

  byte leds = g_pattern;
  if (millis() - g_lastStep < NOTE_LENGTH)
    leds = leds ^ (1 << g_playing);
  g_pps.shiftLedWrite(leds);
  g_pps.shift7segPrint(selected + 1); //people count from 1
}
