# PicoProtoShield library

An Arduino library for the [PicoProtoShield](https://github.com/ZachEnglish/PicoProtoShield), a learning board for young students of computer science and electronics. It wraps every part on the board in one simple object, so students can start doing fun things right away.

It is the Raspberry Pi Pico 2 version of the [NanoProtoShield library](https://github.com/ZachEnglish/NanoProtoShield), with the same function names the same examples, and new ones for the parts the old board did not have.

> **Status:** The board has not been built yet. Every example compiles for the Pico 2, but nothing here has run on real hardware.

```cpp
#include "PicoProtoShield.h"

PicoProtoShield g_pps;

void setup() {
  g_pps.begin();
}

void loop() {
  g_pps.shift7segPrint(g_pps.rotaryRead()); // show the knob's position on the two digits
}
```

## Install

1. **Add the Pico to the Arduino IDE.** In **File > Preferences**, add this to **Additional boards manager URLs**:

   ```text
   https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json
   ```

   Then open **Tools > Board > Boards Manager** and install **Raspberry Pi Pico/RP2040/RP2350** by Earle F. Philhower, III.
2. **Pick the board.** Choose **Tools > Board > Raspberry Pi Pico 2**.
3. **Install the libraries this one uses** from **Tools > Manage Libraries**. Say yes if it offers to install more that they need.
   - Adafruit SSD1306
   - Adafruit GFX Library
   - Adafruit NeoPixel
   - OneWire
   - DallasTemperature
   - LiquidCrystal I2C (only for the CountTwistsWith1602LCD example)
4. **Install this library.** Download this repository as a ZIP, then use **Sketch > Include Library > Add .ZIP Library**.
5. **Try it.** Open **File > Examples > PicoProtoShield > VerifyBoard**. The up button steps through a test of each part.

If a new Pico does not show up under **Tools > Port**, hold its BOOTSEL button while plugging it in.

## Examples

| Example | What it shows |
| --- | --- |
| AnalogToRGB | Three knobs mix the color of the RGB LEDs |
| AnimateBitmap | Smiley faces fall down the OLED |
| BatteryLevel | Show how full the battery is |
| ClapLights | Clap to turn the lights on and off |
| CountTwists | Count knob turns on the two digits |
| CountTwistsMomentumOLED | Faster twists count for more |
| CountTwistsWith1602LCD | Use an add-on LCD |
| DrawBitmap | Draw pictures on the OLED |
| DrawCircle | Size a circle with the knob, and use a custom pinout |
| GyroAccRGB | Tilt the board to change colors |
| LightSensingLights | A light meter on the red LEDs |
| MemoryRGB | Color memory game with saved settings |
| RotaryLight | Move a light with the knob |
| SerialMessages | Two boards send button presses to each other |
| ServoKnob | Turn a servo motor with a knob |
| ShowButtonPress | Read a button directly |
| ShowButtonPressInterrupt | Count button presses with interrupts |
| SpeedGame | Reaction time game |
| TemperatureToRGB | Warm the sensor to go from blue to red |
| Thermostat | Control a heater relay |
| VerifyBoard | Test the whole board |
| WhistleColors | Whistle to pick a color |

## Pins

These are the connections when every jumper cap is fitted. In code, use GPIO numbers: `6` means GP6.

| Part | Pin | Part | Pin |
| --- | --- | --- | --- |
| Up button | GP6 | Shift register latch | GP17 |
| Down button | GP7 | Shift register clock | GP18 |
| Left button | GP8 | Shift register data | GP19 |
| Right button | GP9 | Temperature sensor | GP20 |
| Encoder A | GP2 | Motion sensor interrupt | GP21 |
| Encoder B | GP3 | RGB LEDs | GP22 |
| Encoder button | GP13 | Pot 1 | GP26 |
| I2C SDA | GP4 | Pot 2 or microphone | GP27 |
| I2C SCL | GP5 | Pot 3 or light sensor | GP28 |
| Speaker clock (BCLK) | GP10 | Infrared receiver | GP14 |
| Speaker word clock (LRCLK) | GP11 | Infrared LED | GP15 |
| Speaker data | GP12 | Servo | GP16 |
| Serial TX | GP0 | Serial RX | GP1 |

Two pins are shared, and a jumper picks which part is connected:

| Jumper | Pin | Choices |
| --- | --- | --- |
| JP1 | GP28 | **POT3** (pot 3) or **LIGHT** (light sensor) |
| JP3 | GP27 | **POT2** (pot 2) or **MIC** (microphone) |

The motion sensor (0x6A), battery gauge (0x36), and OLED (0x3C) share the I2C pins.

If you rewire the board, pass your own pinout to `begin()`. The DrawCircle example shows how.

## Listening for sounds

Set jumper JP3 to **MIC**. Call `micUpdate()` in every loop, then ask what it heard:

| Function | What it tells you |
| --- | --- |
| `micHeardClap()` | True once for each clap |
| `micHearsWhistle()` | True while someone whistles |
| `micHearsTone(440)` | True while a tone close to 440 Hz plays |
| `micGetTone()` | The pitch in Hz, or 0 if there is no clear tone |
| `micGetLoudness()` | How loud it is, in volts |

Each `micUpdate()` listens for about 1/40 of a second. Sounds made while the sketch is doing something slow, such as drawing on the OLED, are missed. The limits for what counts as a clap or whistle are the `MIC_` values in `PicoProtoShield.h`. They still need tuning on a real board.

## Moving a sketch from the NanoProtoShield

1. Change `NanoProtoShield` to `PicoProtoShield`, both in the `#include` and where the object is made.
2. Knobs and the light sensor now read 0 to 3.3 V instead of 0 to 5 V. Use `BOARD_VOLTAGE` in place of `5.0`.
3. Change any pin numbers you typed yourself. **Never connect a 5 V signal to a Pico pin.**
4. A custom pinout is now an array of `byte` instead of `INDEX_PINS`.
5. `EEPROM` needs `EEPROM.begin(size)` in `setup()`, and `EEPROM.commit()` to really save. Do not call `commit()` from a button interrupt.

## Not done yet

- Sound: the speaker's pins are defined, but there are no functions for it.
- Infrared: the pins are defined, but there are no functions for sending or receiving.

## License

[MIT](LICENSE). One example is adapted from Adafruit's code under the BSD license. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
