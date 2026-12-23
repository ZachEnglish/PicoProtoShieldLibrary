/*  TemperatureToRGB.ino

    Purpose:
      Learn how to read from the temperature sensor. Also how to set the color of the
      RGB pixels using a hue value.

    What it does:
      This example sets the color of the 8 RGB LEDs based on the temperature of the
      temperature sensor. It is supposed to go from a "cool" blue to a "warm" red in
      the span of room temperature to "pinched between fingers" temperature.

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

//Feel free to ignore the math going on inside this function, understanding it
//requires quite a bit of color space understanding and math.
//For the curious: https://en.wikipedia.org/wiki/HSL_and_HSV will get you started.
uint16_t get_hue_from_temperature(float t, float cold, float hot) {
  float hue;

  if (t < cold)
    t = cold;
  if (t > hot)
    t = hot;

  //The color wheel goes from 0 to 65535. Red is at 0 and blue is two thirds of the way around.
  hue = 43690.0f * (hot - t) / (hot - cold);

  return hue;
}

void loop() {
  uint16_t hue;

  g_pps.takeTemperatureReading();
  hue = get_hue_from_temperature(g_pps.getTempF(), 80, 90);

  g_pps.rgbSetPixelsColor( g_pps.rgbGetColorFromHsv(hue));
  g_pps.rgbShow();
}
