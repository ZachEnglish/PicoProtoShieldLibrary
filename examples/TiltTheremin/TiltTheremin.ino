/*  TiltTheremin.ino

    Purpose:
      Learn how to turn a sensor reading into something else, in this case a sound.
      A theremin is an instrument that is played without touching it.

    What it does:
      Tilt the board around its X direction to slide the pitch up and down. Pot 1
      sets the volume. The RGB LEDs change color with the pitch.

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      Keep the board still and level when it starts, while it calculates offsets.
      Flat is the middle pitch.
      Each octave is twice the pitch of the one below, so the same amount of tilt
      should multiply the pitch by the same amount. That is what pow() is for.
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;

const float MIDDLE_PITCH = NOTE_A4;
const float MOST_TILT = 45; //degrees. Tilting further than this makes no difference

unsigned long g_lastDraw = 0;

void setup() {
  g_pps.begin();
  g_pps.oledPrint(F("Calculating gyro offset, do not move the board"));
  g_pps.oledDisplay();
  g_pps.mpuCalculateOffsets(1000);
  g_pps.oledClear();
  g_pps.oledPrintln(F("Tilt me!"));
  g_pps.oledDisplay();
}

void loop() {
  g_pps.mpuUpdate();
  float tilt = constrain(g_pps.mpuGetAngleX(), -MOST_TILT, MOST_TILT);

  float octaves = tilt / MOST_TILT; //-1 is one octave down, and 1 is one octave up
  g_pps.speakerTone(MIDDLE_PITCH * pow(2, octaves));
  g_pps.speakerVolume(g_pps.pot1Read() * 100 / BOARD_VOLTAGE);

  if (millis() - g_lastDraw > 50) { //update the LEDs 20 times a second
    g_lastDraw = millis();
    uint16_t hue = (octaves + 1) * 25000; //0 is red and 50000 is purple
    g_pps.rgbSetPixelsColor(g_pps.rgbGetColorFromHsv(hue));
    g_pps.rgbShow();
  }
}
