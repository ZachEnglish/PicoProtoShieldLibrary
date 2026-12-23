/*  ShowButtonPressInterrupt.ino

    Purpose:
      Interrupt driven setting of buttons. Simple OLED text.

    What it does:
      This example displays the number of times the LEFT, RIGHT, DOWN, and ROT buttons have
      had their interrupts triggered using the OLED display.

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      None
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;

volatile int g_leftCount = 0;
volatile int g_rightCount = 0;
volatile int g_downCount = 0;
volatile int g_rotCount = 0;

void setup() {
  g_pps.begin();

  g_pps.setLeftButtonInterrupt(leftPressed, BUTTON_PRESSED);

  g_pps.setRightButtonInterrupt(rightPressed, BUTTON_RELEASED);

  g_pps.setDownButtonInterrupt(downPressed, BUTTON_CHANGED);

  g_pps.setRotaryEncoderButtonInterrupt(rotPressed, BUTTON_PRESSED);
}

void loop() {
  g_pps.oledClear();

  g_pps.oledPrintln(F("Left (P) count is: "));
  g_pps.oledPrint(F("     "));
  g_pps.oledPrintln(g_leftCount);

  g_pps.oledPrintln(F("Right (R) count is: "));
  g_pps.oledPrint(F("     "));
  g_pps.oledPrintln(g_rightCount);

  g_pps.oledPrintln(F("Down (C) count is: "));
  g_pps.oledPrint(F("     "));
  g_pps.oledPrintln(g_downCount);

  g_pps.oledPrintln(F("Rot (P) count is: "));
  g_pps.oledPrint(F("     "));
  g_pps.oledPrintln(g_rotCount);

  g_pps.oledDisplay();
}

//called by the button interrupt
void leftPressed() {
  g_leftCount++;
}

void rightPressed() {
  g_rightCount++;
}

void downPressed(){
  g_downCount++;
}

void rotPressed(){
  g_rotCount++;
}
