/*  BoardToBoard.ino

    Purpose:
      Learn how two boards can send messages to each other with light.

    What it does:
      Put this on two boards and point them at each other. Twist the rotary knob to
      pick a number from 0 to 99, and press the right button to send it. The other
      board shows it on the two digits and beeps.

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      Everyone in the room can see your messages! Pick a PAIR_NUMBER that nobody
      else uses, and put the same one on both boards. Boards ignore messages from
      other pairs.
      If two boards send at the same moment, the messages get mixed up and neither
      one arrives. Just send it again.
      Bend the infrared LED so it points at the other board.
*/

#include "PicoProtoShield.h"

const byte PAIR_NUMBER = 1; //1 to 255. Change this so your messages don't mix with others in the room

const int NUMBER_COUNT = 100; //0 to 99

PicoProtoShield g_pps;

int g_lastNumber = -1;
bool g_rightWasPressed = false;

void setup() {
  g_pps.begin();
}

void loop() {
  //Pick a number. The knob can go below 0, so add NUMBER_COUNT to get back to 0-99.
  int number = g_pps.rotaryRead() % NUMBER_COUNT;
  if (number < 0)
    number += NUMBER_COUNT;
  if (number != g_lastNumber) {
    g_lastNumber = number;
    showNumberToSend(number);
  }

  //Send it once each time the button goes down
  bool rightIsPressed = g_pps.buttonRightPressed();
  if (rightIsPressed && !g_rightWasPressed)
    g_pps.irSend(PAIR_NUMBER, number); //the pair number goes where a TV remote would put the kind of device
  g_rightWasPressed = rightIsPressed;

  //Is there a message for us?
  if (g_pps.irReceived() && g_pps.irAddress() == PAIR_NUMBER) {
    g_pps.shift7segPrint(g_pps.irCommand());
    g_pps.speakerTone(NOTE_C6, 100);
  }
}

void showNumberToSend(int number) {
  g_pps.oledClear();
  g_pps.oledSetTextSize(1);
  g_pps.oledPrint(F("Pair "));
  g_pps.oledPrintln(PAIR_NUMBER);
  g_pps.oledPrintln(F("Right button sends:"));
  g_pps.oledPrintln();
  g_pps.oledSetTextSize(3);
  g_pps.oledPrint(number);
  g_pps.oledDisplay();
}
