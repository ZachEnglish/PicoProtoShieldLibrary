/*  DrawBitmap.ino

    Purpose:
        The purpose of this example is to show how to draw a bitmap onto the OLED

    What it does:
        Draws a snowflake and a smiley

    TODOs (Things that are broken/not yet working/could be improved):
        None

    Special Notes:
        None
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;

#define SNOWFLAKE_HEIGHT   16
#define SNOWFLAKE_WIDTH    16
static const unsigned char PROGMEM snowflakeBmp[] =
{ 0b00000000, 0b11000000,
  0b00000001, 0b11000000,
  0b00000001, 0b11000000,
  0b00000011, 0b11100000,
  0b11110011, 0b11100000,
  0b11111110, 0b11111000,
  0b01111110, 0b11111111,
  0b00110011, 0b10011111,
  0b00011111, 0b11111100,
  0b00001101, 0b01110000,
  0b00011011, 0b10100000,
  0b00111111, 0b11100000,
  0b00111111, 0b11110000,
  0b01111100, 0b11110000,
  0b01110000, 0b01110000,
  0b00000000, 0b00110000
};

#define SMILEY_HEIGHT   16
#define SMILEY_WIDTH    16
static const unsigned char PROGMEM smileyBmp[] =
{ 0b00000111, 0b11100000,
  0b00001000, 0b00010000,
  0b00110000, 0b00001100,
  0b00100000, 0b00000100,
  0b01000100, 0b00100010,
  0b10001010, 0b01010010,
  0b10000100, 0b00100001,
  0b10000000, 0b00000001,
  0b10000000, 0b00000001,
  0b10000000, 0b00000001,
  0b10010000, 0b00001010,
  0b01001000, 0b00010010,
  0b00100111, 0b11100100,
  0b00110000, 0b00001100,
  0b00001100, 0b00110000,
  0b00000011, 0b11000000
};

void setup() {
  g_pps.begin();
}

void loop() {
  int x, y;

  x = (OLED_SCREEN_WIDTH - SNOWFLAKE_WIDTH) / 2;
  y = (OLED_SCREEN_HEIGHT - SNOWFLAKE_HEIGHT) / 2;

  g_pps.oledClear();

  g_pps.oledDrawBitmap(x, y - 20, snowflakeBmp, SNOWFLAKE_WIDTH, SNOWFLAKE_HEIGHT);

  g_pps.oledDrawBitmap(x, y + 20, smileyBmp, SMILEY_WIDTH, SMILEY_HEIGHT);

  g_pps.oledDisplay();
}
