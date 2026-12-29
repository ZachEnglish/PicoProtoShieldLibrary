/*  LaserTag.ino

    Purpose:
      A game for two or more boards that uses the infrared LED, the infrared
      receiver, the speaker, and the lights together.

    What it does:
      Point the board at another player and press the right button to fire. When you
      are hit, the RGB LEDs flash red, you lose a life, and the OLED says who got
      you. The red LEDs show how many lives you have left. When they are all gone,
      press the up button to play again.

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      Give every player their own PLAYER_NUMBER before uploading.
      Bend the infrared LED so it points straight ahead. It is only infrared light,
      like a TV remote, not a real laser.
      Infrared bounces off walls, so it is possible to hit someone around a corner.
*/

#include "PicoProtoShield.h"

const byte PLAYER_NUMBER = 1; //1 to 255. Every player needs a different one

const byte GAME_CODE = 0x7A;  //marks a code as a shot in this game, so TV remotes can't hit anyone
const int START_LIVES = 5;
const int RELOAD_TIME = 500;  //milliseconds between shots
const int SAFE_TIME = 1500;   //milliseconds after a hit when you can't be hit again

PicoProtoShield g_pps;

int g_lives;
unsigned long g_lastShot = 0;
unsigned long g_lastHit = 0;

void setup() {
  g_pps.begin();
  startGame();
}

void loop() {
  bool gotCode = g_pps.irReceived(); //always check, so old codes don't pile up

  if (g_lives == 0) {
    if (g_pps.buttonUpPressed())
      startGame();
    return; //no shooting or being hit until the next game
  }

  bool isSafe = millis() - g_lastHit < SAFE_TIME;
  if (gotCode && g_pps.irAddress() == GAME_CODE && !isSafe)
    getHit(g_pps.irCommand()); //the command is the number of the player who fired

  if (g_pps.buttonRightPressed() && millis() - g_lastShot > RELOAD_TIME)
    fire();
}

void startGame() {
  g_lives = START_LIVES;
  g_lastHit = millis(); //a moment to get ready
  showLives();

  g_pps.oledClear();
  g_pps.oledSetTextSize(2);
  g_pps.oledPrint(F("Player "));
  g_pps.oledPrintln(PLAYER_NUMBER);
  g_pps.oledDisplay();
}

void fire() {
  g_lastShot = millis();
  g_pps.irSend(GAME_CODE, PLAYER_NUMBER);

  //Pew! Slide quickly from a high pitch to a low one
  for (int pitch = 2500; pitch > 400; pitch -= 50) {
    g_pps.speakerTone(pitch);
    delay(2);
  }
  g_pps.speakerStop();
}

void getHit(int shooter) {
  g_lives--;
  showLives();

  g_pps.oledClear();
  g_pps.oledSetTextSize(2);
  g_pps.oledPrint(F("Hit by "));
  g_pps.oledPrintln(shooter);
  if (g_lives == 0) {
    g_pps.oledPrintln(F("GAME OVER"));
    g_pps.oledSetTextSize(1);
    g_pps.oledPrintln(F("Up to play again"));
  }
  g_pps.oledDisplay();

  g_pps.rgbSetPixelsColor(255, 0, 0);
  g_pps.rgbShow();
  playHitSound();
  g_pps.rgbClear();

  g_lastHit = millis(); //safe for a little while
}

void playHitSound() {
  if (g_lives > 0) {
    g_pps.speakerTone(NOTE_C3, 400);
    delay(400);
  } else {
    const int SAD_NOTES[] = {NOTE_G4, NOTE_FS4, NOTE_F4, NOTE_E4};
    for (int i = 0; i < 4; i++) {
      g_pps.speakerTone(SAD_NOTES[i], 250);
      delay(300);
    }
  }
}

void showLives() {
  g_pps.shiftLedWrite((1 << g_lives) - 1); //turns on one LED for each life
}
