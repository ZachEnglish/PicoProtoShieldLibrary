/*  GyroAccRGB.ino

    Purpose:
      Learn how to get readings from the Gyroscope/acceleromter (LSM6DS3TR-C).
      Learn how to set the RGB color of the 8 RGB LEDs.

    What it does:
      This example sets the hue and brightness of the RGB LEDs based on readings
      from the acceleromter and gyroscope. The goal is to see them changed by
      tilting the board different directions.

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      Lying flat, the LEDs are off. Tilting left/right and forward/back brings up
      red and green, and spinning the board brings up blue. The Z angle comes from
      the gyroscope only, so blue slowly drifts even when the board is still.
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;

//timer used for gyro calculations
long g_timer = 0;

void setup() {
  g_pps.begin();

  g_pps.oledPrint(F("Calculating gyro offset, do not move the board"));
  g_pps.oledDisplay();
  g_pps.mpuCalculateOffsets(1000);
  g_pps.clearAllDisplays();
}


//Turns an angle into a brightness: 0 degrees is off and 180 degrees (all the
//way around) is full. Tilting either direction works the same, so there is no
//sudden jump from off to full when the angle goes just below 0.
uint8_t mapAngleToRgb(float a) {
  while (a > 180.0f)
    a -= 360.0f;
  while (a < -180.0f)
    a += 360.0f;
  return ( fabsf(a) * (255.0f / 180.0f) );
}

void loop() {
  float x, y, z;

  g_pps.mpuUpdate();

  if (millis() - g_timer > 100) { // update LEDs 10x every second
    x = g_pps.mpuGetAngleX();
    y = g_pps.mpuGetAngleY();
    z = g_pps.mpuGetAngleZ();

    g_pps.rgbSetPixelsColor(mapAngleToRgb(x), mapAngleToRgb(y), mapAngleToRgb(z));
    g_pps.rgbShow();

    g_pps.oledClear();

    g_pps.oledPrint(F("ANGLE X: ")); g_pps.oledPrintln(x, 2);
    g_pps.oledPrint(F("ANGLE Y: ")); g_pps.oledPrintln(y, 2);
    g_pps.oledPrint(F("ANGLE Z: ")); g_pps.oledPrintln(z, 2);
    g_pps.oledPrint(F("R : ")); g_pps.oledPrintln(mapAngleToRgb(x));
    g_pps.oledPrint(F("G. : ")); g_pps.oledPrintln(mapAngleToRgb(y));
    g_pps.oledPrint(F("B : ")); g_pps.oledPrintln(mapAngleToRgb(z));
    g_pps.oledDisplay();

    g_timer = millis();
  }
}
