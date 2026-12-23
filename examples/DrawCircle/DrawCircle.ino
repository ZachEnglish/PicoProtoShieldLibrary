/*  DrawCircle.ino

    Purpose:
        The purpose of this example is to show how to draw on the OLED using the
        rotary encoder, and how to use the pinout overriding functionality.

    What it does:
        A circle will be drawn in the center of the display which can be sized
        using the rotary encoder and moved with the four directional buttons.

    TODOs (Things that are broken/not yet working/could be improved):
        Directional button control, mentioned in the previous section, is not
        implemented.

    Special Notes:
        This works with the normal jumper caps. To try out a custom pinout, take
        the jumper caps off of "BTN_UP" and "ENC_B" and connect those pins across
        each other with extra wires ("ENC_B" -> GP6 and "BTN_UP" -> GP3). Then
        uncomment the definition of SWAP_UP_BUTTON_AND_ENCODER_B below. The
        sketch should work just like it did before.

        The NanoProtoShield needed this swap to keep up with a fast twist because
        only two of the Nano's pins had fast interrupts. Every pin on the Pico
        has them, so here it is just for practice.
*/

#include "PicoProtoShield.h"

//#define SWAP_UP_BUTTON_AND_ENCODER_B

PicoProtoShield g_pps(FEATURE_ALL);
int lastRotary = -1;

void setup() {
#ifdef SWAP_UP_BUTTON_AND_ENCODER_B
  //Create a custom pinout for this sketch. Swap the rotary encoder pin B and the up button.
  byte custom_pinout[INDEX_PIN_COUNT];
  initializePinIndexToDefault(custom_pinout);
  custom_pinout[INDEX_PIN_UP_BUTTON] = PIN_DEFAULT_ROT_ENC_B;
  custom_pinout[INDEX_PIN_ROT_ENC_B] = PIN_DEFAULT_UP_BUTTON;
  g_pps.begin(custom_pinout);
#else
  g_pps.begin();
#endif
}

void loop() {
  bool stateChanged = false;
  int currentRotary = g_pps.rotaryRead();

  stateChanged = (currentRotary != lastRotary);

  if (stateChanged) {
    lastRotary = currentRotary;
    g_pps.oledClear();
    g_pps.oledPrint(F("Radius: "));
    g_pps.oledPrint(currentRotary);
    g_pps.oledDrawCircle(64, 32, currentRotary);
    g_pps.oledDisplay();
  }
}
