/*  SpeedGame.ino

    Purpose:
      Show how to use random time delays to make a game that tests reaction
      time. Uses lots of global state.

    What it does:
      Shows red RGB LEDs and a "Get ready" message. When the RGB LEDs go
      green you are supposed to press and hold the up button as fast as you
      can. Your reaction time is displayed and the highest score (fastest
      time) is saved as a reference. Get your best score!

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      None
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;

int gameDelay; //how many milliseconds to wait before testing the reaction time
unsigned long startTime;
unsigned long reactionTime;
unsigned long fastestTime;
bool buttonAlreadyPressed;  //here to make sure we only handle the button press one time
bool hasButtonBeenUp;       //only here to check for cheaters
bool gameInProgress;        //used to know if a game is currently in progress. False when a game has finished.

void setup(){
    g_pps.begin();

    g_pps.useLightMeterToSeedRandom();
    gameInProgress = false;
    fastestTime = 10000;
}

void loop(){
    if(g_pps.buttonUpPressed()){
        //the button is pressed. See if it has even been up in this game (make sure they are not cheating)
        if(hasButtonBeenUp == false){
            //they are totally cheating
            buttonAlreadyPressed = true;
            displayCheater();

            gameInProgress = false;
        }
        if(buttonAlreadyPressed == false){
            //the button IS pressed and it hasn't been handled yet
            buttonAlreadyPressed = true;

            reactionTime = millis() - startTime;
            if(reactionTime < fastestTime){
                fastestTime = reactionTime;
            }
            
            displayEndGame();
            
            gameInProgress = false;
        }
    } else { //Up button is, uh, well, up
        hasButtonBeenUp = true; //not cheating

        if(gameInProgress == false){ //if we don't have a game in progress, start one!
            gameInProgress = true;
            buttonAlreadyPressed = false;
            hasButtonBeenUp = false;

            playGame();
        }
    }
}

void getNewGameDelay(int lowSec, int highSec){
    gameDelay = random(lowSec*1000,highSec*1000); //one second to ten seconds
}

void displayGetReady(){
    g_pps.rgbSetPixelsColor(255,0,0);
    g_pps.rgbShow();

    g_pps.oledClear();
    g_pps.oledPrintln("Get ready...");
    //g_pps.oledPrint("Your delay is ");
    //g_pps.oledPrintln(gameDelay);
    g_pps.oledDisplay();
}

void displayGo(){
    g_pps.rgbSetPixelsColor(0,255,0);
    g_pps.rgbShow();

    g_pps.oledPrintln("Go!!!");
    g_pps.oledDisplay();
}

void displayCheater(){
    g_pps.rgbSetPixelsColor(255,255,0);
    g_pps.rgbShow();

    g_pps.oledClear();
    g_pps.oledPrintln("You cheater!!");
    g_pps.oledDisplay();
}

void displayEndGame(){
    g_pps.rgbSetPixelsColor(0,0,255);
    g_pps.rgbShow();

    g_pps.oledPrintln("Your time:");
    g_pps.oledPrint(reactionTime);
    g_pps.oledPrintln("ms");
    g_pps.oledPrintln("Fastest time:");
    g_pps.oledPrint(fastestTime);
    g_pps.oledPrintln("ms");
    if(reactionTime == fastestTime){
        g_pps.oledPrintln("High Score!!!");
    }
    g_pps.oledDisplay();
}

void playGame(){
    getNewGameDelay(1,10);

    displayGetReady();

    delay(gameDelay);

    displayGo();

    startTime = millis();
    reactionTime = 0;
}
