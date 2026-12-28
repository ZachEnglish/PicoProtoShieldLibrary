#ifndef PICOPROTOSHIELD_H
#define PICOPROTOSHIELD_H

#include "Arduino.h"
#include <SPI.h> //for talking to OLED display
#include <Wire.h> //for talking to OLED display and the gyro/accelerometer
#include <Adafruit_GFX.h> //for talking to OLED display
#include <Adafruit_SSD1306.h> //for talking to OLED display
#include <Adafruit_NeoPixel.h> //for talking to RGB LEDs
#include <OneWire.h> //for talking to one wire devices like the temperature sensor.
#include <Servo.h> //for moving a servo motor
#include <DallasTemperature.h> //for talking to the temperature sensor
#include "PicoProtoShieldNotes.h" //names for musical notes, like NOTE_C4


// ------------- RGB LED DEFINES -------------
// How many NeoPixels are attached to the Pico?
#define RGB_LED_COUNT 8


// ------------- OLED DISPLAY DEFINES -------------
#define OLED_SCREEN_WIDTH 128 // OLED display width, in pixels
#define OLED_SCREEN_HEIGHT 64 // OLED display height, in pixels
#define OLED_RESET -1 // Reset pin # (or -1 if sharing Arduino reset pin)
#define OLED_ADDRESS 0x3C
#define OLED_COLOR_BLACK SSD1306_BLACK
#define OLED_COLOR_WHITE SSD1306_WHITE
#define OLED_COLOR_INVERT SSD1306_INVERT


// ------------- GYRO/ACCELEROMETER DEFINES -------------
#define MPU_ADDRESS 0x6A //I2C address of the LSM6DSV or LSM6DS3TR-C


// ------------- BATTERY DEFINES -------------
#define BATTERY_ADDRESS 0x62 //I2C address of the CW2015 battery gauge


// ------------- MICROPHONE DEFINES -------------
//These are worked out on paper. Adjust them if a real board turns out to be too jumpy or too deaf.
#define MIC_QUIET 0.03f            //volts. Anything softer is treated as silence
#define MIC_CLAP_VOLTAGE 0.2f      //volts. A clap has to be at least this loud...
#define MIC_CLAP_JUMP 5.0f         //...and this many times louder than the sound just before it
#define MIC_CLAP_GAP 150           //milliseconds to ignore after a clap, so its echo doesn't count
#define MIC_WHISTLE_LOWEST 800.0f  //Hz. Most people's talking is lower than this
#define MIC_WHISTLE_HIGHEST 4000.0f //Hz


// ------------- ANALOG DEFINES -------------
#define BOARD_VOLTAGE 3.3f //The highest voltage a knob or the light sensor can give. (It was 5 V on the NanoProtoShield.)
#define ANALOG_TO_VOLTAGE (BOARD_VOLTAGE / 1023.0f) //Multiply by to convert an analog reading (0-1023) to voltage level
#define VOLTAGE_TO_RGB (255.0f / BOARD_VOLTAGE) //Multiply by to convert a voltage to an RGB value (0-255)

enum INDEX_PINS {
    INDEX_PIN_LEFT_BUTTON,
    INDEX_PIN_RIGHT_BUTTON,
    INDEX_PIN_UP_BUTTON,
    INDEX_PIN_DOWN_BUTTON,
    INDEX_PIN_ROT_ENC_BUTTON,
    INDEX_PIN_ROT_ENC_A,
    INDEX_PIN_ROT_ENC_B,
    INDEX_PIN_SHIFT_LATCH,
    INDEX_PIN_SHIFT_CLOCK,
    INDEX_PIN_SHIFT_DATA,
    INDEX_PIN_TEMPERATURE,
    INDEX_PIN_RGB_LED,
    INDEX_PIN_POT1,
    INDEX_PIN_POT2,
    INDEX_PIN_POT3,
    INDEX_PIN_PHOTO,
    INDEX_PIN_IR_RX,
    INDEX_PIN_IR_TX,
    INDEX_PIN_I2C_SDA,
    INDEX_PIN_I2C_SCL,
    INDEX_PIN_I2S_BCLK,
    INDEX_PIN_I2S_LRCLK,
    INDEX_PIN_I2S_DATA,
    INDEX_PIN_MPU_INT,
    INDEX_PIN_MIC,
    INDEX_PIN_SERVO,
    INDEX_PIN_COUNT
};
//Default wiring when every jumper cap is fitted. This is the only place the pin numbers live.
//They are GPIO numbers: 6 means GP6 on the Pico.
#define PIN_DEFAULT_LEFT_BUTTON     8
#define PIN_DEFAULT_RIGHT_BUTTON    9
#define PIN_DEFAULT_UP_BUTTON       6
#define PIN_DEFAULT_DOWN_BUTTON     7
#define PIN_DEFAULT_ROT_ENC_BUTTON  13
#define PIN_DEFAULT_ROT_ENC_A       2
#define PIN_DEFAULT_ROT_ENC_B       3
#define PIN_DEFAULT_SHIFT_LATCH     17
#define PIN_DEFAULT_SHIFT_CLOCK     18
#define PIN_DEFAULT_SHIFT_DATA      19
#define PIN_DEFAULT_TEMPERATURE     20
#define PIN_DEFAULT_RGB_LED         22
#define PIN_DEFAULT_POT1            26
#define PIN_DEFAULT_POT2            27 //Shared by pot 2 and the microphone. Jumper JP3 picks which one is connected.
#define PIN_DEFAULT_POT3            28 //Shared by pot 3 and the light sensor. Jumper JP1 picks which one is connected.
#define PIN_DEFAULT_PHOTO           28 //Same pin as pot 3, see above.
#define PIN_DEFAULT_IR_RX           14
#define PIN_DEFAULT_IR_TX           15
#define PIN_DEFAULT_I2C_SDA         4
#define PIN_DEFAULT_I2C_SCL         5
#define PIN_DEFAULT_I2S_BCLK        10 //Speaker amplifier. LRCLK always has to be the pin right after BCLK.
#define PIN_DEFAULT_I2S_LRCLK       11
#define PIN_DEFAULT_I2S_DATA        12
#define PIN_DEFAULT_MPU_INT         21 //Gyro/accelerometer interrupt. Not used by this library yet.
#define PIN_DEFAULT_MIC             27 //Same pin as pot 2, see above.
#define PIN_DEFAULT_SERVO           16
#define PIN_DEFAULT_SERIAL_TX       0 //The serial socket is just the Pico's normal Serial1, so use that. See the SerialMessages example.
#define PIN_DEFAULT_SERIAL_RX       1

enum DISPLAYS { 
    DISPLAY_NONE        = 0,
    DISPLAY_RGB_LEDS    = bit(0),
    DISPLAY_SHIFT_LEDS  = bit(1),
    DISPLAY_SHIFT_7SEG  = bit(2),
    DISPLAY_OLED        = bit(3)
    };
//Lets displays be combined, e.g. DISPLAY_OLED | DISPLAY_RGB_LEDS
constexpr DISPLAYS operator|(DISPLAYS a, DISPLAYS b) { return (DISPLAYS)((int)a | (int)b); }

enum BUTTON { BUTTON_UP, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_ROTARY, BUTTON_COUNT };

enum BUTTON_ACTION { BUTTON_PRESSED, BUTTON_RELEASED, BUTTON_CHANGED };

enum FEATURES {
    FEATURE_NONE            = 0, //please tell me why you are using this
    FEATURE_OLED            = bit(0),
    FEATURE_ROTARY_TWIST    = bit(1),
    FEATURE_ROT_ENC_BUTTON  = bit(2),
    FEATURE_MPU             = bit(3),
    FEATURE_RGB             = bit(4),
    FEATURE_SHIFTS          = bit(5),
    FEATURE_BUTTON_UP       = bit(6),
    FEATURE_BUTTON_DOWN     = bit(7),
    FEATURE_BUTTON_LEFT     = bit(8),
    FEATURE_BUTTON_RIGHT    = bit(9),
    FEATURE_IR_TX           = bit(10),
    FEATURE_IR_RX           = bit(11)
    };
//Lets features be combined, e.g. FEATURE_OLED | FEATURE_RGB
constexpr FEATURES operator|(FEATURES a, FEATURES b) { return (FEATURES)((int)a | (int)b); }
#define FEATURE_ALL (FEATURE_OLED           | \
                     FEATURE_ROTARY_TWIST   | \
                     FEATURE_ROT_ENC_BUTTON | \
                     FEATURE_MPU            | \
                     FEATURE_RGB            | \
                     FEATURE_SHIFTS         | \
                     FEATURE_BUTTON_UP      | \
                     FEATURE_BUTTON_DOWN    | \
                     FEATURE_BUTTON_LEFT    | \
                     FEATURE_BUTTON_RIGHT   | \
                     FEATURE_IR_TX          | \
                     FEATURE_IR_RX)


//Declare class object to abstract and hide many of the complexities of the board
class PicoProtoShield {
    public:
    
    //Class constructor. Remembers which features were asked for. begin() is what sets them up.
    PicoProtoShield(FEATURES features = FEATURE_ALL);
    ~PicoProtoShield();

    //begin() should be called in the setup() part of any script that uses a global PicoProtoShield object.
    //Sets up all the I/O pins and begins the member classes and prepares them for use.
    //Pass in a pinout only if you moved jumper wires around. See the DrawCircle example.
    void begin(const byte pinout[] = NULL);

    byte getPin(INDEX_PINS pin) { return m_pinout[pin]; }

    //Should be called each refresh of the OLED display so new things will be drawn without the old still
    //hanging around. Wipes the display buffer clean and sets the cursor (for text) at the top of the
    //display. Still requires oledDisplay() to be called to actually see the change on the physical OLED
    //as this just updates the buffer.
    void oledClear();
    void oledDisplay(int clear_after = 0);
    void oledInvert(bool i) {if(m_oled) m_oled->invertDisplay(i);}
    
    void oledSetTextSize(uint8_t size) { if(m_oled) m_oled->setTextSize(size); }
    void oledSetTextSize(uint8_t xSize, uint8_t ySize) { if(m_oled) m_oled->setTextSize(xSize, ySize); }
    size_t oledPrint(const __FlashStringHelper *f)  { return m_oled? m_oled->print(f) : 0; }
    size_t oledPrint(const String &s)               { return m_oled? m_oled->print(s) : 0; }
    size_t oledPrint(const char c[])                { return m_oled? m_oled->print(c) : 0; }
    size_t oledPrint(char c)                        { return m_oled? m_oled->print(c) : 0; }
    size_t oledPrint(unsigned char c, int b = DEC)  { return m_oled? m_oled->print(c,b) : 0; }
    size_t oledPrint(int i, int b = DEC)            { return m_oled? m_oled->print(i,b) : 0; }
    size_t oledPrint(unsigned int i, int b= DEC)    { return m_oled? m_oled->print(i,b) : 0; }
    size_t oledPrint(long i, int b = DEC)           { return m_oled? m_oled->print(i,b) : 0; }
    size_t oledPrint(unsigned long i, int b = DEC)  { return m_oled? m_oled->print(i,b) : 0; }
    size_t oledPrint(double d, int digits = 2)      { return m_oled? m_oled->print(d,digits) : 0; }
    size_t oledPrint(const Printable& p)            { return m_oled? m_oled->print(p) : 0; }
    size_t oledPrintln(const __FlashStringHelper *f)    { return m_oled? m_oled->println(f) : 0; }
    size_t oledPrintln(const String &s)                 { return m_oled? m_oled->println(s) : 0; }
    size_t oledPrintln(const char c[])                  { return m_oled? m_oled->println(c) : 0; }
    size_t oledPrintln(char c)                          { return m_oled? m_oled->println(c) : 0; }
    size_t oledPrintln(unsigned char c, int b = DEC)    { return m_oled? m_oled->println(c,b) : 0; }
    size_t oledPrintln(int i, int b = DEC)              { return m_oled? m_oled->println(i,b) : 0; }
    size_t oledPrintln(unsigned int i, int b = DEC)     { return m_oled? m_oled->println(i,b) : 0; }
    size_t oledPrintln(long i, int b = DEC)             { return m_oled? m_oled->println(i,b) : 0; }
    size_t oledPrintln(unsigned long i, int b = DEC)    { return m_oled? m_oled->println(i,b) : 0; }
    size_t oledPrintln(double d, int digits = 2)        { return m_oled? m_oled->println(d,digits) : 0; }
    size_t oledPrintln(const Printable& p)              { return m_oled? m_oled->println(p) : 0; }
    size_t oledPrintln(void)                            { return m_oled? m_oled->println() : 0; }
    
    void oledDrawPixel(int16_t x, int16_t y, uint16_t color = OLED_COLOR_WHITE) { if(m_oled) m_oled->drawPixel(x,y,color); }
                                                    //color is OLED_COLOR_BLACK, OLED_COLOR_WHITE, or OLED_COLOR_INVERT
    void oledDrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color = OLED_COLOR_WHITE)
        { if(m_oled) m_oled->drawLine(x0, y0, x1, y1, color); }
    void oledDrawRect(int16_t x0, int16_t y0, int16_t width, int16_t height, uint16_t color = OLED_COLOR_WHITE)
        { if(m_oled) m_oled->drawRect(x0, y0, width, height, color); }
    void oledDrawCircle(int16_t x0, int16_t y0, int16_t radius, uint16_t color = OLED_COLOR_WHITE)
        { if(m_oled) m_oled->drawCircle(x0, y0, radius, color); }
    void oledDrawFilledCircle(int16_t x0, int16_t y0, int16_t radius, uint16_t color = OLED_COLOR_WHITE)
        { if(m_oled) m_oled->fillCircle(x0, y0, radius, color); }
    void drawTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color = OLED_COLOR_WHITE)
        { if(m_oled) m_oled->drawTriangle(x0, y0, x1, y1, x2, y2, color); }
    void drawFilledTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color = OLED_COLOR_WHITE)
        { if(m_oled) m_oled->fillTriangle(x0, y0, x1, y1, x2, y2, color); }
    void oledDrawRoundRect(int16_t x0, int16_t y0, int16_t width, int16_t height, int16_t radius, uint16_t color = OLED_COLOR_WHITE)
        { if(m_oled) m_oled->drawRoundRect(x0, y0, width, height, radius, color); }
    void oledDrawFilledRoundRect(int16_t x0, int16_t y0, int16_t width, int16_t height, int16_t radius, uint16_t color = OLED_COLOR_WHITE)
        { if(m_oled) m_oled->fillRoundRect(x0, y0, width, height, radius, color); }
    
    void oledDrawBitmap(int16_t x, int16_t y, const uint8_t bitmap[], int16_t width, int16_t height, uint16_t color = OLED_COLOR_WHITE)
        { if(m_oled) m_oled->drawBitmap(x, y, bitmap, width, height, color); }
    void oledDrawBitmap(int16_t x, int16_t y, uint8_t *bitmap, int16_t width, int16_t height, uint16_t color = OLED_COLOR_WHITE)
        { if(m_oled) m_oled->drawBitmap(x, y, bitmap, width, height, color); }

    // Fill strip pixels one after another with a color. Strip is NOT cleared
    // first; anything there will be covered pixel by pixel. Pause for 'wait'
    // amount of time between each pixel. Can be interrupted by a
    // PicoProtoShield::interrupt() call or a button event if m_rgbInterrupt
    // is set to true (via PicoProtoShield::rgbSetButtonInterrupt)
    void rgbColorWipe(uint8_t r, uint8_t g, uint8_t b, int wait);
    // Rainbow cycle along whole strip. Pass delay time (in ms) between frames.
    // Can be interrupted by a PicoProtoShield::interrupt() call or a button
    // event if m_rgbInterrupt is set to true (via PicoProtoShield::rgbSetButtonInterrupt)
    void rgbRainbow(int wait);
    //Clears the RGB LED strip and calls show so that the changes are seen
    void rgbClear();
    void rgbSetPixelColor(uint8_t pixel, uint8_t r, uint8_t g, uint8_t b)   {if(m_rgb) m_rgb->setPixelColor( pixel % RGB_LED_COUNT, m_rgb->Color(r,g,b));};
    //These LEDs also have a separate white light, w. The other rgb functions leave it off.
    void rgbSetPixelColor(uint8_t pixel, uint8_t r, uint8_t g, uint8_t b, uint8_t w)   {if(m_rgb) m_rgb->setPixelColor( pixel % RGB_LED_COUNT, m_rgb->Color(r,g,b,w));};
    void rgbSetPixelColor(uint8_t pixel, uint32_t color)                    {if(m_rgb) m_rgb->setPixelColor( pixel, color );};
    //Set the color of all the pixels
    void rgbSetPixelsColor(uint8_t r, uint8_t g, uint8_t b);
    void rgbSetPixelsColor(uint32_t color);
    void rgbSetBrightness(uint8_t brightness)   {if(m_rgb) m_rgb->setBrightness(brightness);};
    void rgbShow() {if(m_rgb) m_rgb->show();};
    uint32_t rgbGetColorFromHsv(uint16_t hue, uint8_t sat=255, uint8_t val=255) {return Adafruit_NeoPixel::ColorHSV(hue,sat,val);}
    uint32_t rgbGetColorFromRGB(uint8_t r, uint8_t g, uint8_t b) {return Adafruit_NeoPixel::Color(r,g,b);}

    //The analog inputs read from 0 to BOARD_VOLTAGE.
    //Pot 3 and the light sensor share one pin, so jumper JP1 decides which one these really read.
    //Pot 2 shares its pin with the microphone, so it only works when jumper JP3 is set to POT2.
    float pot1Read() {return analogRead(getPin(INDEX_PIN_POT1)) * ANALOG_TO_VOLTAGE;}
    float pot2Read() {return analogRead(getPin(INDEX_PIN_POT2)) * ANALOG_TO_VOLTAGE;}
    float pot3Read() {return analogRead(getPin(INDEX_PIN_POT3)) * ANALOG_TO_VOLTAGE;}
    float lightMeterRead() {return analogRead(getPin(INDEX_PIN_PHOTO)) * ANALOG_TO_VOLTAGE;}
    //Makes random() give different numbers after every reset. Mixes in the Pico's own random number
    //hardware, so it still works when jumper JP1 is not set to the light sensor.
    void useLightMeterToSeedRandom() {randomSeed(analogRead(getPin(INDEX_PIN_PHOTO)) ^ rp2040.hwrand32());}

    int rotaryRead();
    void rotaryWrite(int value);
    void rotaryEnableMomemtum();
    void rotaryDisableMomemtum();
    bool rotaryGetMomemtum();

    //Write left and right out to the 7 segment display digits
    //These are raw bytes, so they follow the formatting described where
    //g_map_7seg is defined in PicoProtoShield.cpp
    void shift7segWrite(byte left, byte right);
    //Prints a number to the 7 segment display. Can handle 0-255 by
    //using the decimal places to indicate 100 or 200
    void shift7segPrint(uint8_t num);
    //Prints a two digit hex number to the 7 segment display
    void shift7segPrintHex(uint8_t num);
    byte shift7segLeftRead() {return ~m_shift7segLeft;}
    byte shift7segRightRead() {return ~m_shift7segRight;}
    //Shift out b to the single color LEDs. Stores what was shifted
    //so when the 7 segmenet display is also used it does not get
    //lost or erased (since both of those are in series in HW).
    void shiftLedWrite(byte b);
    byte shiftLedRead() {return m_shiftLed;}
    //Clear out everything shift register related, the 7 segment display
    //and the 8 single color LEDs
    void shiftClear();
    //Go through a test pattern on the shift register displays
    void shiftTestSequence(int wait);

    //Takes a temperature reading and stores it for retrieval later.
    //Not a super fast function because the sensor needs most of a
    //second to measure, so don't call it in any tight loop
    void takeTemperatureReading();
    float getTempC() {return m_temperatureC;}
    float getTempF() {return ((m_temperatureC * 1.8f) + 32.0f) ;}

    //The "mpu" is the gyroscope/accelerometer. Leave the board still while the offsets are calculated.
    //Waits for 'wait' ms first so the board can settle after a button press.
    void mpuCalculateOffsets(int wait);
    //Takes a new reading. Call it often (every loop) because the angles are built up from many small turns.
    void mpuUpdate();
    float mpuGetTemp(){ return m_mpuTemp; }           //degrees C
    float mpuGetAccX(){ return m_mpuAcc[0]; }         //in g, so 1.0 is normal gravity
    float mpuGetAccY(){ return m_mpuAcc[1]; }
    float mpuGetAccZ(){ return m_mpuAcc[2]; }
    float mpuGetGyroX(){ return m_mpuGyro[0]; }       //degrees per second
    float mpuGetGyroY(){ return m_mpuGyro[1]; }
    float mpuGetGyroZ(){ return m_mpuGyro[2]; }
    float mpuGetAccAngleX(){ return m_mpuAccAngleX; } //degrees, from gravity only
    float mpuGetAccAngleY(){ return m_mpuAccAngleY; } //yup, no Z
    float mpuGetAngleX(){ return m_mpuAngle[0]; }     //degrees, from the gyro and gravity together
    float mpuGetAngleY(){ return m_mpuAngle[1]; }
    float mpuGetAngleZ(){ return m_mpuAngle[2]; }     //gyro only, so it slowly drifts

    //The microphone. Set jumper JP3 to MIC first.
    //micUpdate() listens for about 1/40 of a second. Call it often (every loop), then ask about what it heard.
    //Sounds made while your sketch is busy with something else are missed.
    void micUpdate();
    float micGetLoudness() { return m_micLoudness; }  //volts, 0 is silent. About 1 is as loud as it goes
    float micGetTone() { return m_micTone; }          //pitch in Hz (100-4000), or 0 if there isn't a clear tone
    bool micHeardClap() { return m_micClap; }         //true for one update for each clap (or other sudden bang)
    bool micHearsWhistle() { return m_micWhistleCount >= 2; } //true for as long as the whistle lasts
    //True for as long as a tone close to this pitch lasts. A piano key is about 6 percent away from the next one.
    bool micHearsTone(float hz, float percent = 3);

    //Turns a servo to an angle from 0 to 180 and holds it there
    void servoWrite(int degrees);
    //Stops holding the servo, so it goes limp and quiet
    void servoRelease();

    //The battery gauge. All of these are 0/false if the gauge doesn't answer, which is normal without a battery.
    //The first reading after a battery is connected can take up to half a second, because the gauge has to wake up.
    //With USB plugged in and no battery, the charger can fool the gauge into showing numbers that mean nothing.
    bool batteryFound();
    float batteryVolts();   //about 4.2 is full and 3.3 is nearly empty
    float batteryPercent(); //0 to 100

    //Calling interrupt lets the PicoProtoShield know that any function which may take a while (e.g. RGB sequences) should
    //check to see if they need to do an early abort. This allows for a faster UI response when using buttons for navigation
    void interrupt() {m_interrupt++;}

    //Clears all the displays on the PicoProtoShield. Can set an exception
    //so a display does not flash when it is in use yet it is desired to
    //ensure the rest of the displays are cleared out.
    void clearAllDisplays(DISPLAYS exception = DISPLAY_NONE);
    
    //Set up interrupts for button presses and releases. Every Pico pin can interrupt.
    void setUpButtonInterrupt(void (*buttonEvent)(void), const BUTTON_ACTION ba = BUTTON_PRESSED);
    void setDownButtonInterrupt(void (*buttonEvent)(void), const BUTTON_ACTION ba = BUTTON_PRESSED);
    void setRightButtonInterrupt(void (*buttonEvent)(void), const BUTTON_ACTION ba = BUTTON_PRESSED);
    void setLeftButtonInterrupt(void (*buttonEvent)(void), const BUTTON_ACTION ba = BUTTON_PRESSED);
    void setRotaryEncoderButtonInterrupt(void (*buttonEvent)(void), const BUTTON_ACTION ba = BUTTON_PRESSED);
    void clearUpButtonInterrupt();
    void clearDownButtonInterrupt();
    void clearRightButtonInterrupt();
    void clearLeftButtonInterrupt();
    void clearRotaryEncoderButtonInterrupt();

    //Simple functions to directly read the CURRENT state of a button. Pressed is true, unpressed is false. Have to poll on your own
    bool buttonUpPressed(){ return (m_features & FEATURE_BUTTON_UP)? digitalRead(getPin(INDEX_PIN_UP_BUTTON)) == HIGH : false; }
    bool buttonDownPressed(){ return (m_features & FEATURE_BUTTON_DOWN)? digitalRead(getPin(INDEX_PIN_DOWN_BUTTON)) == HIGH : false; }
    bool buttonRightPressed(){ return (m_features & FEATURE_BUTTON_RIGHT)? digitalRead(getPin(INDEX_PIN_RIGHT_BUTTON)) == HIGH : false; }
    bool buttonLeftPressed(){ return (m_features & FEATURE_BUTTON_LEFT)? digitalRead(getPin(INDEX_PIN_LEFT_BUTTON)) == HIGH : false; }
    bool buttonRotaryPressed(){ return (m_features & FEATURE_ROT_ENC_BUTTON)? digitalRead(getPin(INDEX_PIN_ROT_ENC_BUTTON)) == LOW : false; }//Hardware has this input inverted (active low)

    //The speaker plays one note at a time, from 30 to 4000 Hz. Notes have names, like NOTE_C4.
    //The sound carries on by itself while your sketch does other things.
    //Make the first call from setup() or loop(), not from a button interrupt.
    void speakerTone(float hz);                        //plays until you change it or stop it
    void speakerTone(float hz, unsigned long ms);      //plays for a set time. NOTE_REST gives a timed silence
    void speakerStop();
    bool speakerIsPlaying();                           //true until the note (or timed silence) is finished
    void speakerVolume(float percent);                 //0 to 100, starts at 50

    //The infrared receiver. It understands most TV remotes.
    //Call irReceived() often (every loop). It is true once for each button press, then the other two say what it was.
    //The first call switches the receiver on.
    bool irReceived();
    uint16_t irAddress() { return m_irAddress; }       //which kind of device the code is for
    uint16_t irCommand() { return m_irCommand; }       //which button it was
    //Sends a code with the infrared LED, the same way many TV remotes do (it is called NEC).
    //Takes about 1/12 of a second. The same code again within 1/10 of a second looks like one long press.
    //The board ignores its own codes, unless hearMyself is true.
    void irSend(uint16_t address, uint8_t command, bool hearMyself = false);

    private:
    void shiftWriteAll();
    bool mpuBegin();
    bool batteryWake();
    bool mpuWriteRegister(byte reg, byte value);
    bool i2cWriteRegister(byte address, byte reg, byte value);
    bool i2cReadRegisters(byte address, byte reg, byte values[], byte count);
    bool mpuReadSensor(float acc[3], float gyro[3], float *temp);

    FEATURES                m_features;
    byte                    m_pinout[INDEX_PIN_COUNT];

    Adafruit_SSD1306        *m_oled;
    OneWire                 *m_oneWire;
    DallasTemperature       *m_tempSensor;
    Adafruit_NeoPixel       *m_rgb;
    Servo                   *m_servo;

    byte                    m_shift7segLeft;
    byte                    m_shift7segRight;
    byte                    m_shiftLed;

    volatile byte           m_interrupt;

    float                   m_temperatureC;

    bool                    m_mpuFound;
    float                   m_mpuTemp;
    float                   m_mpuAcc[3];
    float                   m_mpuGyro[3];
    float                   m_mpuGyroOffset[3];
    float                   m_mpuAccAngleX;
    float                   m_mpuAccAngleY;
    float                   m_mpuAngle[3];
    unsigned long           m_mpuLastUpdate; //in microseconds
    bool                    m_mpuHasAngle;

    float                   m_micLoudness;
    float                   m_micTone;
    float                   m_micBackground; //how loud it has been lately, in volts
    int                     m_micUpdateCount;
    int                     m_micWhistleCount;
    bool                    m_micClap;
    unsigned long           m_micLastClap;

    uint16_t                m_irAddress;
    uint16_t                m_irCommand;
};

int incrementValueWithMaxRollover(int value, int max);
int decrementValueWithMaxRollover(int value, int max);
void initializePinIndexToDefault(byte *iPen);

#endif //#ifndef PICOPROTOSHIELD_H
