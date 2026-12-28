/*  VerifyBoard.ino

    Purpose:
      This example is used to verify that the HW is fully functional.

    What it does:
      Goes through several test modes by using the 'up' button to transition between
      them. Uses the OLED to give a brief description of the current test.

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      Don't worry about trying to understand all of this one! It is big.
      Some parts share a pin: pot 3 with the light sensor (jumper JP1), and pot 2
      with the microphone (jumper JP3). The screen says how to set the jumpers.
      The servo test only moves something if a servo is plugged in.
      For the infrared test, hold white paper a hand's width in front of the
      infrared LED and receiver, so the light bounces back.
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;

enum TESTS {
  TEST_RGB_LEDS,
  TEST_7SEG,
  TEST_7SEG_FAST,
  TEST_SHIFT_LEDS,
  TEST_SHIFT_LEDS_FAST,
  TEST_BUTTONS,
  TEST_ROTARY,
  TEST_POTS,
  TEST_LIGHT_SENSE,
  TEST_TEMPERATURE,
  TEST_IR,
  TEST_SPEAKER,
  TEST_MPU,
  TEST_MIC,
  TEST_SERVO,
  TEST_BATTERY,
  TEST_COUNT_OF_TESTS
};
volatile TESTS g_currentTest = TEST_RGB_LEDS;
TESTS g_lastTest = TEST_COUNT_OF_TESTS;
int g_counter; //incremented every loop cycle. Used by some tests to show change
long g_timer = 0; //timer used for gyro calculations
int g_claps = 0; //how many claps the microphone test has heard
int g_irSent = 0;  //how many codes the infrared test has sent
int g_irHeard = 0; //and how many of them came back
int g_note = 0; //which note the speaker test is playing
const int SCALE[] = {NOTE_C4, NOTE_D4, NOTE_E4, NOTE_F4, NOTE_G4, NOTE_A4, NOTE_B4, NOTE_C5, NOTE_REST};

//declare these functions before they are used so the compiler is happy
//they are defined at the end of the file (after the loop)
void isrIncrementTest();
void setUpTest(const __FlashStringHelper *title, const __FlashStringHelper *desciption = NULL, bool doDisplay = true, DISPLAYS extra = DISPLAY_NONE);

void setup() {
  g_pps.begin();
  g_counter = 0;
  g_pps.oledPrint(F("Booting and calculating gyro offsets, please leave level"));
  g_pps.oledDisplay();
  g_pps.mpuCalculateOffsets(1000);
  g_pps.clearAllDisplays();
  g_pps.setUpButtonInterrupt(isrIncrementTest, BUTTON_PRESSED); //make the UP button run the function that advances the test
}

void loop() {
  float lightLevel = 0.0f;
  byte whichBit = 0;
  //Every test in the list below should have a "if(isFirstTime)" call at the beginning of the test to protect the setup
  bool skipOled = (g_currentTest == TEST_SHIFT_LEDS_FAST || g_currentTest == TEST_7SEG_FAST || g_currentTest == TEST_ROTARY || g_currentTest == TEST_MPU || g_currentTest == TEST_MIC || g_currentTest == TEST_SPEAKER );
  bool isFirstTime = g_lastTest != g_currentTest;

  if (isFirstTime && g_lastTest == TEST_SERVO)
    g_pps.servoRelease();
  if (isFirstTime && g_lastTest == TEST_SPEAKER)
    g_pps.speakerStop();

  g_lastTest = g_currentTest;

  g_counter++;

  //print "'Up' for next(#/#)"
  if (isFirstTime || !skipOled) {
    g_pps.oledClear();
    g_pps.oledPrint(F("'Up' for next ("));
    g_pps.oledPrint(g_currentTest + 1);
    g_pps.oledPrint(F("/"));
    g_pps.oledPrint(TEST_COUNT_OF_TESTS);
    g_pps.oledPrintln(F(")"));
  }

  switch (g_currentTest) {
    case TEST_RGB_LEDS:
      setUpTest( F("RGB LEDs"), F("Rainbow colors cycling"), true, DISPLAY_RGB_LEDS );
      g_pps.rgbRainbow(1);
      break;

    case TEST_7SEG:
      setUpTest( F("7 Segment LEDs"), F("Counting up in hex."), true, DISPLAY_SHIFT_7SEG );
      g_pps.shift7segPrintHex(g_counter);
      break;

    case TEST_7SEG_FAST:
      if (isFirstTime) {
        setUpTest(F("7 Segment LEDs"), F("Counting up in hex without redrawing the OLED."), true, DISPLAY_SHIFT_7SEG );
      }
      g_pps.shift7segPrintHex(g_counter);
      break;

    case TEST_SHIFT_LEDS:
      setUpTest( F("Shift LEDs"), F("Filling up via binary counting."), true, DISPLAY_SHIFT_LEDS );
      g_pps.shiftLedWrite(g_counter);
      break;

    case TEST_SHIFT_LEDS_FAST:
      if (isFirstTime) {
        setUpTest( F("Shift LEDs"), F("Filling up via binary counting without redrawing the OLED."), true, DISPLAY_SHIFT_LEDS );
      }
      g_pps.shiftLedWrite(g_counter);
      break;

    case TEST_BUTTONS:
      setUpTest(F("Button test"), NULL, false);
      printButtonState(F("LEFT :"),  g_pps.buttonLeftPressed());
      printButtonState(F("RIGHT :"), g_pps.buttonRightPressed());
      printButtonState(F("DOWN :"),  g_pps.buttonDownPressed());
      g_pps.oledDisplay();
      break;

    case TEST_ROTARY:
      if (isFirstTime) {
        setUpTest( F("Rotary Encoder"), F("Encoder state on 7 segment. Press to zero."), true, DISPLAY_SHIFT_7SEG );
      }
      if (g_pps.buttonRotaryPressed())
        g_pps.rotaryWrite(0);
      g_pps.shift7segPrintHex(g_pps.rotaryRead());
      break;

    case TEST_POTS:
      setUpTest(F("Analog Pots"), NULL, false);
      g_pps.oledPrint(F("POT1(V): ")); g_pps.oledPrintln(g_pps.pot1Read(), 3);
      g_pps.oledPrint(F("POT2(V): ")); g_pps.oledPrintln(g_pps.pot2Read(), 3);
      g_pps.oledPrint(F("POT3(V): ")); g_pps.oledPrintln(g_pps.pot3Read(), 3);
      g_pps.oledPrintln(F("Set JP3 to POT2 and JP1 to POT3."));
      g_pps.oledDisplay();
      break;

    case TEST_LIGHT_SENSE:
      setUpTest(F("Light sensor"), F("LEDs serve as light level indicator. Set JP1 to LIGHT."), true, DISPLAY_SHIFT_LEDS);
      lightLevel =  g_pps.lightMeterRead();
      whichBit = min(lightLevel * 8.0f / BOARD_VOLTAGE, 7.0f);
      g_pps.shiftLedWrite(1 << whichBit);
      break;

    case TEST_TEMPERATURE:
      setUpTest(F("Temperature"), NULL, false);
      g_pps.takeTemperatureReading();
      g_pps.oledPrintln(g_pps.getTempF());
      g_pps.oledDisplay();
      break;

    case TEST_IR:
      setUpTest(F("Infrared"), NULL, false);
      if (isFirstTime) {
        g_irSent = 0;
        g_irHeard = 0;
      }
      g_irSent++;
      g_pps.irSend(0x55, g_irSent, true); //true lets the board hear its own code
      if (g_pps.irReceived() && g_pps.irAddress() == 0x55 && g_pps.irCommand() == (g_irSent & 0xFF))
        g_irHeard++;
      g_pps.oledPrintln(F("Hold white paper in front of the LED and receiver."));
      g_pps.oledPrint(F("Sent:  ")); g_pps.oledPrintln(g_irSent);
      g_pps.oledPrint(F("Heard: ")); g_pps.oledPrintln(g_irHeard);
      g_pps.oledDisplay();
      delay(200);
      break;

    case TEST_SPEAKER:
      if (isFirstTime) {
        setUpTest(F("Speaker"), F("Playing a scale, over and over."));
        g_note = 0;
      }
      if (!g_pps.speakerIsPlaying()) {
        g_pps.speakerTone(SCALE[g_note], 250);
        g_note = incrementValueWithMaxRollover(g_note, sizeof(SCALE) / sizeof(SCALE[0]));
      }
      break;

    case TEST_MPU:
      if (isFirstTime) {
        setUpTest(F("Gyro/Accel."), NULL, false);
      }
      g_pps.mpuUpdate();

      if (millis() - g_timer > 1000) { // print data every second
        g_lastTest = TEST_COUNT_OF_TESTS; // hack to force update the OLED only when we change the data on the screen
        g_pps.oledPrint(F("TEMP (C): ")); g_pps.oledPrintln(g_pps.mpuGetTemp(), 0);
        g_pps.oledPrint(F("ANGLE X: ")); g_pps.oledPrintln(g_pps.mpuGetAngleX(), 0);
        g_pps.oledPrint(F("ANGLE Y: ")); g_pps.oledPrintln(g_pps.mpuGetAngleY(), 0);
        g_pps.oledPrint(F("ANGLE Z: ")); g_pps.oledPrintln(g_pps.mpuGetAngleZ(), 0);
        g_pps.oledDisplay();
        g_timer = millis();
      }
      break;

    case TEST_MIC:
      if (isFirstTime) {
        setUpTest(F("Microphone"), F("Set JP3 to MIC. Clap to count on the 7 segment, louder lights more LEDs."), true, DISPLAY_SHIFT_LEDS | DISPLAY_SHIFT_7SEG);
        g_claps = 0;
      }
      g_pps.micUpdate();
      if (g_pps.micHeardClap())
        g_claps++;
      g_pps.shift7segPrint(g_claps);
      whichBit = min(g_pps.micGetLoudness() * 8.0f, 8.0f);
      g_pps.shiftLedWrite((1 << whichBit) - 1);
      break;

    case TEST_SERVO:
      setUpTest(F("Servo"), F("Turning back and forth"));
      g_pps.servoWrite((millis() / 1000) % 2 ? 135 : 45);
      break;

    case TEST_BATTERY:
      setUpTest(F("Battery"), NULL, false);
      if (g_pps.batteryFound()) {
        g_pps.oledPrint(F("Volts: ")); g_pps.oledPrintln(g_pps.batteryVolts(), 2);
        g_pps.oledPrint(F("Percent: ")); g_pps.oledPrintln(g_pps.batteryPercent(), 0);
      } else {
        g_pps.oledPrintln(F("No battery found"));
      }
      g_pps.oledDisplay();
      break;

    case TEST_COUNT_OF_TESTS: //not a real test, just how many there are
      break;
  } //end switch
}//end loop()

// Interrupt Service Routine (ISR) to walk through the tests
void isrIncrementTest() {
  g_currentTest = (TESTS)incrementValueWithMaxRollover(g_currentTest, TEST_COUNT_OF_TESTS);
  g_pps.interrupt();
}

void setUpTest(const __FlashStringHelper *title, const __FlashStringHelper *desciption, bool doDisplay, DISPLAYS extra) {
  g_pps.clearAllDisplays( DISPLAY_OLED | extra );
  g_pps.oledPrintln(title);
  if (desciption)
    g_pps.oledPrintln(desciption);
  if (doDisplay)
    g_pps.oledDisplay();
}

void printButtonState(const __FlashStringHelper *name, bool pressed) {
  g_pps.oledPrint(name);
  g_pps.oledPrintln(pressed ? F("Pressed") : F("Released"));
}
