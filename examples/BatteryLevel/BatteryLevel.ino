/*  BatteryLevel.ino

    Purpose:
      Show how to read the battery gauge.

    What it does:
      Shows the battery's voltage and how full it is on the OLED. The 8 red LEDs
      are a bar graph.

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      With USB plugged in and no battery, the charger can make the gauge show
      numbers that mean nothing.
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;

void setup() {
  g_pps.begin();
}

void loop() {
  g_pps.oledClear();

  if (g_pps.batteryFound()) {
    float percent = g_pps.batteryPercent();

    g_pps.oledPrint(F("Volts: "));
    g_pps.oledPrintln(g_pps.batteryVolts(), 2);
    g_pps.oledPrint(F("Percent: "));
    g_pps.oledPrintln(percent, 0);

    int howManyLeds = percent * 8.0f / 100.0f + 0.5f; //the 0.5 rounds to the nearest whole LED
    g_pps.shiftLedWrite((1 << howManyLeds) - 1);
  } else {
    g_pps.oledPrintln(F("No battery found"));
    g_pps.shiftLedWrite(0);
  }

  g_pps.oledDisplay();
  delay(1000);
}
