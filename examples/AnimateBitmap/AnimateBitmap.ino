/*  AnimateBitmap.ino

    Purpose:
      Show how to create a bitmap and draw it on the OLED display

    What it does:
      Draws a smiley face and makes it move around the display

    TODOs (Things that are broken/not yet working/could be improved):
        None

    Special Notes:
      Draws (hehehe) heavily from the Adafruit SSD1306 example ssd1306_128x64_i2c.ino
*/

#include "PicoProtoShield.h"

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

PicoProtoShield g_pps;

#define NUMBER_OF_BITMAPS 10
#define XPOS   0 // Indexes into the 'bitmapInfo' array
#define YPOS   1
#define DELTAY 2
int8_t bitmapInfo[NUMBER_OF_BITMAPS][3];

void setup() {
  g_pps.begin();

  for (int i = 0; i < NUMBER_OF_BITMAPS; i++) {
    bitmapInfo[i][XPOS]   = random(1 - SMILEY_WIDTH, OLED_SCREEN_WIDTH);
    bitmapInfo[i][YPOS]   = -SMILEY_HEIGHT;
    bitmapInfo[i][DELTAY] = random(1, 6); //how fast the bitmaps move "fall" on the screen
  }
}

void loop() {
  g_pps.oledClear();

  //draw the bitmaps
  for (int i = 0; i < NUMBER_OF_BITMAPS; i++) {
    g_pps.oledDrawBitmap(bitmapInfo[i][XPOS], bitmapInfo[i][YPOS], smileyBmp, SMILEY_WIDTH, SMILEY_HEIGHT);
  }

  g_pps.oledDisplay();
  delay(200);

  //Update coordinates of each bitmap...
  for (int i = 0; i < NUMBER_OF_BITMAPS; i++) {
    bitmapInfo[i][YPOS] += bitmapInfo[i][DELTAY];
    // If bitmap is off the bottom of the screen...
    if (bitmapInfo[i][YPOS] >= OLED_SCREEN_HEIGHT) {
      // Reinitialize to a random position, just off the top
      bitmapInfo[i][XPOS]   = random(1 - SMILEY_WIDTH, OLED_SCREEN_WIDTH);
      bitmapInfo[i][YPOS]   = -SMILEY_HEIGHT;
      bitmapInfo[i][DELTAY] = random(1, 6);
    }
  }
}
