/*  ServoKnob.ino

    Purpose:
      Show how to move a servo motor.

    What it does:
      Turn pot 1 and the servo follows it. The OLED shows the angle.

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      Plug one small (9 g) servo into the SERVO header. Check which way around it
      goes: the signal wire (often orange or yellow) goes to the signal pin.
      Many servos do not quite turn the full 180 degrees.
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;

int g_lastAngle = -1;

void setup() {
  g_pps.begin();
}

void loop() {
  int angle = g_pps.pot1Read() * 180.0f / BOARD_VOLTAGE;

  //Knob readings wiggle a little, so only move when it has really changed
  if (abs(angle - g_lastAngle) >= 2) {
    g_lastAngle = angle;
    g_pps.servoWrite(angle);

    g_pps.oledClear();
    g_pps.oledPrint(F("Angle: "));
    g_pps.oledPrint(angle);
    g_pps.oledDisplay();
  }
}
