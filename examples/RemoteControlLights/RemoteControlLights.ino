/*  RemoteControlLights.ino

    Purpose:
      Learn how a program can remember what it is in the middle of doing. This is
      called a state machine.

    What it does:
      First it asks for two buttons on any TV remote, and remembers them. Then the
      first button turns the RGB LEDs on and off, and the second one changes their
      color.

      Press the down button on the board to pick different buttons.

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      The buttons are forgotten when the power goes off. The MemoryRGB example shows
      how to save things.
      If your remote doesn't seem to work, try it with the RemoteDecoder example.
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;

enum STATES {
  STATE_LEARN_POWER, //waiting for the on/off button
  STATE_LEARN_COLOR, //waiting for the color button
  STATE_READY        //both are known, so control the lights
};
STATES g_state;

//Everything there is to know about one button on the remote
struct RemoteButton {
  uint16_t address;
  uint16_t command;
};
RemoteButton g_powerButton;
RemoteButton g_colorButton;

const int COLOR_COUNT = 6;
bool g_isOn = false;
int g_color = 0;

void setup() {
  g_pps.begin();
  changeState(STATE_LEARN_POWER);
}

void loop() {
  if (g_pps.buttonDownPressed() && g_state != STATE_LEARN_POWER) {
    g_isOn = false;
    showLights();
    changeState(STATE_LEARN_POWER);
  }

  if (!g_pps.irReceived())
    return; //nothing new, so start loop() over again

  RemoteButton received = {g_pps.irAddress(), g_pps.irCommand()};

  switch (g_state) {
    case STATE_LEARN_POWER:
      g_powerButton = received;
      changeState(STATE_LEARN_COLOR);
      break;

    case STATE_LEARN_COLOR:
      if (!isSameButton(received, g_powerButton)) { //one button can't do both jobs
        g_colorButton = received;
        changeState(STATE_READY);
      }
      break;

    case STATE_READY:
      if (isSameButton(received, g_powerButton))
        g_isOn = !g_isOn;
      else if (isSameButton(received, g_colorButton))
        g_color = incrementValueWithMaxRollover(g_color, COLOR_COUNT);
      showLights();
      break;
  }
}

bool isSameButton(RemoteButton a, RemoteButton b) {
  return a.address == b.address && a.command == b.command;
}

void changeState(STATES newState) {
  g_state = newState;

  g_pps.oledClear();
  if (g_state == STATE_LEARN_POWER)
    g_pps.oledPrintln(F("On your remote, press the button to use for on/off"));
  else if (g_state == STATE_LEARN_COLOR)
    g_pps.oledPrintln(F("Now press a different one to use for color"));
  else
    g_pps.oledPrintln(F("Ready! Down button to start over"));
  g_pps.oledDisplay();
}

void showLights() {
  if (g_isOn)
    g_pps.rgbSetPixelsColor(g_pps.rgbGetColorFromHsv(g_color * 65536L / COLOR_COUNT)); //spread the colors around the color wheel
  else
    g_pps.rgbSetPixelsColor(0, 0, 0);
  g_pps.rgbShow();
}
