/*  RemoteDecoder.ino

    Purpose:
      Learn what a remote control really sends, and see numbers in hexadecimal.

    What it does:
      Point a TV remote at the board and press its buttons. The OLED and the
      Serial Monitor show the two numbers in each code:
        address: which kind of device the code is for
        command: which button was pressed

    TODOs (Things that are broken/not yet working/could be improved):
      None

    Special Notes:
      The numbers are shown in hexadecimal, which counts 0 to 9 and then A to F
      before it needs another digit. "0x" in front means that a number is
      hexadecimal.
      Holding a button only counts once.
      Most TV remotes work. Some, such as the ones for air conditioners, send
      longer codes that may not show up right. Remotes that use Bluetooth or radio
      don't send infrared at all.
      Set the Serial Monitor to 115200 baud.
*/

#include "PicoProtoShield.h"

PicoProtoShield g_pps;

int g_codes = 0; //how many codes have been received

void setup() {
  Serial.begin(115200);
  g_pps.begin();
  g_pps.oledPrintln(F("Point a remote at me and press a button"));
  g_pps.oledDisplay();
}

void loop() {
  if (g_pps.irReceived()) {
    g_codes++;

    Serial.print(F("Address: 0x"));
    Serial.print(g_pps.irAddress(), HEX);
    Serial.print(F("  Command: 0x"));
    Serial.println(g_pps.irCommand(), HEX);

    g_pps.oledClear();
    g_pps.oledSetTextSize(1);
    g_pps.oledPrint(F("Code number "));
    g_pps.oledPrintln(g_codes);
    g_pps.oledPrintln();
    g_pps.oledPrintln(F("Address and command:"));
    g_pps.oledSetTextSize(2);
    g_pps.oledPrint(F("0x"));
    g_pps.oledPrintln(g_pps.irAddress(), HEX);
    g_pps.oledPrint(F("0x"));
    g_pps.oledPrintln(g_pps.irCommand(), HEX);
    g_pps.oledDisplay();
  }
}
