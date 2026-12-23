/*  SerialMessages.ino

    Purpose:
      Show how two boards can talk to each other over a wire.

    What it does:
      Press a direction button and its name shows up on the other board.

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      Connect two boards at their SERIAL sockets with three wires:
          TX   ->   RX
          RX   ->   TX
          GND  ->   GND
      TX (transmit) always goes to the other side's RX (receive). Run this same
      sketch on both boards. The socket is 3.3 V only, so do not connect 5 V parts.
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;

void setup() {
  g_pps.begin();
  Serial1.begin(9600); //both boards have to use the same speed

  g_pps.setUpButtonInterrupt(upPressed, BUTTON_PRESSED);
  g_pps.setDownButtonInterrupt(downPressed, BUTTON_PRESSED);
  g_pps.setLeftButtonInterrupt(leftPressed, BUTTON_PRESSED);
  g_pps.setRightButtonInterrupt(rightPressed, BUTTON_PRESSED);

  showMessage("Waiting...");
}

//The buttons put a letter here, and loop() sends it
volatile char g_letterToSend = 0;

void loop() {
  if (g_letterToSend != 0) {
    Serial1.write(g_letterToSend);
    g_letterToSend = 0;
  }

  if (Serial1.available() > 0) {
    char letter = Serial1.read();

    if (letter == 'U')
      showMessage("Up");
    else if (letter == 'D')
      showMessage("Down");
    else if (letter == 'L')
      showMessage("Left");
    else if (letter == 'R')
      showMessage("Right");
  }
}

void showMessage(const char message[]) {
  g_pps.oledClear();
  g_pps.oledSetTextSize(2);
  g_pps.oledPrintln(message);
  g_pps.oledDisplay();
}

void upPressed() {
  g_letterToSend = 'U';
}

void downPressed() {
  g_letterToSend = 'D';
}

void leftPressed() {
  g_letterToSend = 'L';
}

void rightPressed() {
  g_letterToSend = 'R';
}
