#include "Arduino.h"
#include "PicoProtoShield.h"

//Mapping for 7 segment display. dp->decimal point
// AAAAAAA
// F     B
// F     B
//  GGGGG
// E     C
// E     C
// DDDDDDD dp
//
// bit                8 7654321
// byte packed -> 0b(dp)GFEDCBA
const byte g_map_7seg[] = {
  0b00111111, //0
  0b00000110, //1
  0b01011011, //2
  0b01001111, //3
  0b01100110, //4
  0b01101101, //5
  0b01111101, //6
  0b00000111, //7
  0b01111111, //8
  0b01101111, //9
  0b01110111, //A
  0b01111100, //b
  0b00111001, //C
  0b01011110, //d
  0b01111001, //E
  0b01110001  //F
};
//7segment decimal point
//Can be bitwise 'or'ed (single '|') together with the other segments in the g_map_7seg to add the decimal point
#define DEC_7SEG 0b10000000

static volatile int s_rotaryEncoderValue = 0;
static byte s_rotaryEncoderPinA;
static byte s_rotaryEncoderPinB;
static volatile bool s_rotaryEncoderHasMomentum = false;
static void rotaryEncoderIsr();

PicoProtoShield::PicoProtoShield(FEATURES features) {
  m_features = features;

  m_oled       = NULL;
  m_oneWire    = NULL;
  m_tempSensor = NULL;
  m_rgb        = NULL;
  m_servo      = NULL;

  //Initialize the class's memory of what data the shift registers have
  m_shift7segLeft  = 0xFF;
  m_shift7segRight = 0xFF;
  m_shiftLed       = 0x00;
  m_interrupt      = 0;
  m_temperatureC   = 0;

  m_mpuFound      = false;
  m_mpuTemp       = 0;
  m_mpuAccAngleX  = 0;
  m_mpuAccAngleY  = 0;
  m_mpuLastUpdate = 0;
  m_mpuHasAngle   = false;
  for(int i = 0; i < 3; i++) {
    m_mpuAcc[i]        = 0;
    m_mpuGyro[i]       = 0;
    m_mpuGyroOffset[i] = 0;
    m_mpuAngle[i]      = 0;
  }

  m_micLoudness     = 0;
  m_micTone         = 0;
  m_micBackground   = 0;
  m_micUpdateCount  = 0;
  m_micWhistleCount = 0;
  m_micClap         = false;
  m_micLastClap     = 0;

  m_irAddress = 0;
  m_irCommand = 0;

  initializePinIndexToDefault(m_pinout);
}

PicoProtoShield::~PicoProtoShield() {
  delete(m_oled);
  delete(m_tempSensor);
  delete(m_oneWire);
  delete(m_rgb);
  delete(m_servo);
}

void PicoProtoShield::begin(const byte pinout[]){
  if(pinout) {
    for(int i = 0; i < INDEX_PIN_COUNT; i++) {
      m_pinout[i] = pinout[i];
    }
  }

  //The OLED, the gyro/accelerometer, and the battery gauge share the I2C bus
  Wire.setSDA(getPin(INDEX_PIN_I2C_SDA));
  Wire.setSCL(getPin(INDEX_PIN_I2C_SCL));
  Wire.begin();

  if( m_features & FEATURE_MPU ) {
    m_mpuFound = mpuBegin(); //if the sensor does not answer, carry on without it and all of its readings will be 0
  }
  if( m_features & FEATURE_RGB ) {
    //The RGB LEDs have a fourth, white light in them, so each one takes 4 bytes: green, red, blue, white
    m_rgb = new Adafruit_NeoPixel(RGB_LED_COUNT, getPin(INDEX_PIN_RGB_LED), NEO_GRBW + NEO_KHZ800);
  }

  //Set up shift register pins
  if(m_features & FEATURE_SHIFTS){
    pinMode(getPin(INDEX_PIN_SHIFT_LATCH), OUTPUT);
    pinMode(getPin(INDEX_PIN_SHIFT_CLOCK), OUTPUT);
    pinMode(getPin(INDEX_PIN_SHIFT_DATA), OUTPUT);
  }

  //Set up the buttons as imputs
  if(m_features & FEATURE_BUTTON_LEFT){
    pinMode(getPin(INDEX_PIN_LEFT_BUTTON), INPUT);
  }
  if(m_features & FEATURE_BUTTON_RIGHT){
    pinMode(getPin(INDEX_PIN_RIGHT_BUTTON), INPUT);
  }
  if(m_features & FEATURE_BUTTON_UP){
    pinMode(getPin(INDEX_PIN_UP_BUTTON), INPUT);
  }
  if(m_features & FEATURE_BUTTON_DOWN){
    pinMode(getPin(INDEX_PIN_DOWN_BUTTON), INPUT);
  }
  if(m_features & FEATURE_ROT_ENC_BUTTON){
    pinMode(getPin(INDEX_PIN_ROT_ENC_BUTTON), INPUT);
  }
  if(m_features & FEATURE_ROTARY_TWIST){
    pinMode(getPin(INDEX_PIN_ROT_ENC_A), INPUT);
    pinMode(getPin(INDEX_PIN_ROT_ENC_B), INPUT);

    s_rotaryEncoderPinA = getPin(INDEX_PIN_ROT_ENC_A);
    s_rotaryEncoderPinB = getPin(INDEX_PIN_ROT_ENC_B);
    attachInterrupt(digitalPinToInterrupt(s_rotaryEncoderPinA), rotaryEncoderIsr, CHANGE);
    attachInterrupt(digitalPinToInterrupt(s_rotaryEncoderPinB), rotaryEncoderIsr, CHANGE);
  }

  //Set up the RGB strip
  if(m_rgb){
    m_rgb->begin();           // INITIALIZE NeoPixel strip object (REQUIRED)
    m_rgb->show();            // Turn OFF all pixels ASAP
    m_rgb->setBrightness(50); // Set BRIGHTNESS to about 1/5 (max = 255)
  }

  // Set up the OLED display
  if( m_features & FEATURE_OLED ){
    m_oled = new Adafruit_SSD1306(OLED_SCREEN_WIDTH, OLED_SCREEN_HEIGHT, &Wire, OLED_RESET);
    if (!m_oled->begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
      delete(m_oled);
      m_oled = NULL;
    }

    if(m_oled){
      m_oled->setTextSize(1);
      m_oled->setTextColor(SSD1306_WHITE);
    }
  }

  clearAllDisplays();
}


void PicoProtoShield::rgbColorWipe(uint8_t r, uint8_t g, uint8_t b, int wait) {
  if(m_rgb){
    byte startingInterrupt = m_interrupt;
    for(int i = 0; i < RGB_LED_COUNT; i++) {
      rgbSetPixelColor(i, r, g, b);
      rgbShow();
      if(m_interrupt != startingInterrupt)
        return;
      delay(wait);
    }
  }
}

#define RAINBOW_LOOPS 5        //times around the color wheel
#define RAINBOW_STEP 256       //how far around the wheel to move each frame
#define COLOR_WHEEL_SIZE 65536 //hues go from 0 to 65535, starting and ending at red

void PicoProtoShield::rgbRainbow(int wait) {
  if(m_rgb){
    byte startingInterrupt = m_interrupt;
    for(long offset = 0; offset < (long)RAINBOW_LOOPS * COLOR_WHEEL_SIZE; offset += RAINBOW_STEP) {
      //Spread the LEDs evenly around the color wheel, then turn the whole wheel a little every frame
      for(int i = 0; i < RGB_LED_COUNT; i++) {
        uint16_t hue = (offset + (long)i * COLOR_WHEEL_SIZE / RGB_LED_COUNT) % COLOR_WHEEL_SIZE;
        //gamma32 adjusts the brightness to look right to human eyes
        rgbSetPixelColor(i, Adafruit_NeoPixel::gamma32(rgbGetColorFromHsv(hue)));
      }
      rgbShow();
      if(m_interrupt != startingInterrupt)
        return;
      delay(wait);
    }
  }
}

void PicoProtoShield::rgbClear() {
  if(m_rgb){
    m_rgb->clear();
    m_rgb->show();
  }
}

void PicoProtoShield::rgbSetPixelsColor(uint8_t r, uint8_t g, uint8_t b){
  if(m_rgb){
    for(int i = 0; i < RGB_LED_COUNT; i++)
      rgbSetPixelColor(i,r,g,b);
  }
}

void PicoProtoShield::rgbSetPixelsColor(uint32_t color){
  if(m_rgb){
    for(int i = 0; i < RGB_LED_COUNT; i++)
      rgbSetPixelColor(i,color);
  }
}


void PicoProtoShield::oledDisplay(int clear_after) {
  if(m_oled){
    m_oled->display();

    if(clear_after > 0)
    {
      delay(clear_after);
      m_oled->clearDisplay();
    }
  }//if(m_oled)
}

void PicoProtoShield::oledClear() {
  if(m_oled){
    m_oled->clearDisplay();
    m_oled->setCursor(0, 0);
  }
}


//The LEDs and both digits are one long chain of shift registers, so all three bytes get sent every time.
void PicoProtoShield::shiftWriteAll(){
  digitalWrite(getPin(INDEX_PIN_SHIFT_LATCH), LOW);
  shiftOut(getPin(INDEX_PIN_SHIFT_DATA), getPin(INDEX_PIN_SHIFT_CLOCK), MSBFIRST, m_shift7segRight); //this gets shifted to the second display, send it first
  shiftOut(getPin(INDEX_PIN_SHIFT_DATA), getPin(INDEX_PIN_SHIFT_CLOCK), MSBFIRST, m_shift7segLeft);
  shiftOut(getPin(INDEX_PIN_SHIFT_DATA), getPin(INDEX_PIN_SHIFT_CLOCK), MSBFIRST, m_shiftLed);
  digitalWrite(getPin(INDEX_PIN_SHIFT_LATCH), HIGH);
}

void PicoProtoShield::shift7segWrite(byte left, byte right){
  if(m_features & FEATURE_SHIFTS) {
    //invert the input because the 7 segment leds are active low
    m_shift7segLeft = ~left;
    m_shift7segRight = ~right;
    shiftWriteAll();
  }
}

void PicoProtoShield::shift7segPrint(uint8_t num){
  if(m_features & FEATURE_SHIFTS) {
    byte left, right;
    right = num % 10;
    right = g_map_7seg[right] | ((num>=100)?DEC_7SEG:0x00); //get the digit and determine if the decimal is needed
    left = (num / 10) % 10;
    left = g_map_7seg[left] | ((num>=200)?DEC_7SEG:0x00);
    
    shift7segWrite(left, right);
  }
}

void PicoProtoShield::shift7segPrintHex(uint8_t num){
  if(m_features & FEATURE_SHIFTS) {
    byte left, right;
    right = num & 0x0F;
    left = (num & 0xF0)>>4;
    
    shift7segWrite(g_map_7seg[left],g_map_7seg[right]);
  }
}

void PicoProtoShield::shiftLedWrite(byte b){
  if(m_features & FEATURE_SHIFTS) {
    m_shiftLed = b;
    shiftWriteAll();
  }
}

void PicoProtoShield::shiftClear(){
  if(m_features & FEATURE_SHIFTS) {
    shift7segWrite(0x00,0x00);
    shiftLedWrite(0x00);
  }
}

void PicoProtoShield::shiftTestSequence(int wait){
  if(m_features & FEATURE_SHIFTS) {
    shiftLedWrite(0b10101010);
    delay(wait);
    shiftLedWrite(0b01010101);
    delay(wait);
    shiftLedWrite(0x00);

    shift7segWrite(0b10101010, 0b10101010);
    delay(wait);
    shift7segWrite(0b01010101, 0b01010101);
    delay(wait);
    shift7segWrite(0b10101010, 0b01010101);
    delay(wait);
    shift7segWrite(0b01010101, 0b10101010);
    delay(wait);
    shift7segWrite(0x00, 0xFF);
    delay(wait);
    shift7segWrite(0xFF, 0x00);
    delay(wait);
    shiftClear();
  }
}


void PicoProtoShield::takeTemperatureReading(){
  if(!m_tempSensor){
    m_oneWire = new OneWire(getPin(INDEX_PIN_TEMPERATURE));
    m_tempSensor = new DallasTemperature(m_oneWire);
  }

  //Look for the sensor every time, in case it was not connected before
  m_tempSensor->begin();

  m_tempSensor->requestTemperatures();
  m_temperatureC = m_tempSensor->getTempCByIndex(0);
}


void PicoProtoShield::clearAllDisplays(DISPLAYS exceptions){
  if ( !(exceptions & DISPLAY_SHIFT_LEDS) ) {
    shiftLedWrite(0x00);
    }
  if ( !(exceptions & DISPLAY_SHIFT_7SEG) ) {
    shift7segWrite(0x00,0x00);
  }
  if ( !(exceptions & DISPLAY_OLED) ) {
    if(m_oled){
      m_oled->clearDisplay();
      m_oled->display();
    }
  }
  if ( !(exceptions & DISPLAY_RGB_LEDS) ) {
    rgbClear();
  }
}

//The board can have either of two motion sensors, the LSM6DSV or the older LSM6DS3TR-C. They measure the
//same way and keep their readings in the same registers, but they are set up differently.
#define MPU_ID_LSM6DSV     0x70
#define MPU_ID_LSM6DS3TRC  0x6A

#define MPU_REG_WHO_AM_I   0x0F //says which sensor it is
#define MPU_REG_CTRL1      0x10 //accelerometer speed (and range on the LSM6DS3TR-C)
#define MPU_REG_CTRL2      0x11 //gyro speed (and range on the LSM6DS3TR-C)
#define MPU_REG_CTRL3      0x12 //reset and how readings are handed over
#define MPU_REG_CTRL6      0x15 //gyro range on the LSM6DSV
#define MPU_REG_CTRL8      0x17 //accelerometer range on the LSM6DSV
#define MPU_REG_READINGS   0x20 //temperature, gyro X Y Z, then accelerometer X Y Z, each 2 bytes

#define MPU_CTRL3_RESET    0b00000001
#define MPU_CTRL3_NORMAL   0b01000100 //never mix two readings together, and move to the next register by itself

//How much each count is worth. Set by the ranges picked in mpuBegin().
#define MPU_G_PER_COUNT       0.000061f //for a range of 2 g
#define MPU_DEGREES_PER_COUNT 0.0175f   //for a range of 500 degrees per second
#define MPU_COUNTS_PER_C      256.0f    //0 means 25 degrees C

bool PicoProtoShield::mpuWriteRegister(byte reg, byte value){
  return i2cWriteRegister(MPU_ADDRESS, reg, value);
}

bool PicoProtoShield::i2cWriteRegister(byte address, byte reg, byte value){
  Wire.beginTransmission(address);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool PicoProtoShield::i2cReadRegisters(byte address, byte reg, byte values[], byte count){
  Wire.beginTransmission(address);
  Wire.write(reg);
  if(Wire.endTransmission(false) != 0)
    return false;
  if(Wire.requestFrom(address, (int)count) != count)
    return false;
  for(int i = 0; i < count; i++)
    values[i] = Wire.read();
  return true;
}

//Finds out which sensor is there and sets it up. Returns false if there isn't one.
bool PicoProtoShield::mpuBegin(){
  byte id, control;

  if(!i2cReadRegisters(MPU_ADDRESS, MPU_REG_WHO_AM_I, &id, 1))
    return false;
  if(id != MPU_ID_LSM6DSV && id != MPU_ID_LSM6DS3TRC)
    return false;

  //Start fresh. The sensor turns the reset bit back off when it is done.
  mpuWriteRegister(MPU_REG_CTRL3, MPU_CTRL3_RESET);
  int tries = 0;
  do {
    delay(1);
    if(++tries > 50)
      return false;
  } while(!i2cReadRegisters(MPU_ADDRESS, MPU_REG_CTRL3, &control, 1) || (control & MPU_CTRL3_RESET));

  bool ok = mpuWriteRegister(MPU_REG_CTRL3, MPU_CTRL3_NORMAL);
  if(id == MPU_ID_LSM6DSV) {
    ok = ok && mpuWriteRegister(MPU_REG_CTRL6, 0b00000010); //500 degrees per second
    ok = ok && mpuWriteRegister(MPU_REG_CTRL8, 0b00000000); //2 g
    ok = ok && mpuWriteRegister(MPU_REG_CTRL1, 0b00001000); //480 readings per second
    ok = ok && mpuWriteRegister(MPU_REG_CTRL2, 0b00001000); //480 readings per second
  } else {
    ok = ok && mpuWriteRegister(MPU_REG_CTRL1, 0b01100000); //416 readings per second, 2 g
    ok = ok && mpuWriteRegister(MPU_REG_CTRL2, 0b01100100); //416 readings per second, 500 degrees per second
  }
  return ok;
}

//Gets one reading and converts it to g, degrees per second, and degrees C
bool PicoProtoShield::mpuReadSensor(float acc[3], float gyro[3], float *temp){
  byte raw[14];
  int16_t counts[7];

  if(!i2cReadRegisters(MPU_ADDRESS, MPU_REG_READINGS, raw, sizeof(raw)))
    return false;
  for(int i = 0; i < 7; i++)
    counts[i] = (int16_t)(raw[2*i] | (raw[2*i + 1] << 8)); //low byte comes first

  *temp = 25.0f + counts[0] / MPU_COUNTS_PER_C;
  for(int i = 0; i < 3; i++) {
    gyro[i] = counts[1 + i] * MPU_DEGREES_PER_COUNT;
    acc[i]  = counts[4 + i] * MPU_G_PER_COUNT;
  }
  return true;
}

#define MPU_OFFSET_SAMPLES 250
#define MPU_GYRO_WEIGHT 0.98f //How much to trust the gyro over gravity when working out the angles
#define MPU_MAX_GAP 0.5f      //Seconds. Turns made during a longer gap between readings were missed, so skip them

//Keeps an angle between -limit and limit
static float wrapAngle(float angle, float limit){
  while(angle > limit)
    angle -= 2 * limit;
  while(angle < -limit)
    angle += 2 * limit;
  return angle;
}

void PicoProtoShield::mpuCalculateOffsets(int wait){
  if(m_mpuFound){
    float acc[3], gyro[3], temp;
    float sum[3] = {0, 0, 0};
    int samples = 0;

    delay(wait);
    //The board is not moving, so whatever the gyro says now is its error. Average lots of readings of it.
    for(int i = 0; i < MPU_OFFSET_SAMPLES; i++) {
      if(mpuReadSensor(acc, gyro, &temp)) {
        for(int axis = 0; axis < 3; axis++)
          sum[axis] += gyro[axis];
        samples++;
      }
      delay(3); //a new reading is ready at least every 2.4ms
    }
    for(int axis = 0; axis < 3; axis++) {
      m_mpuGyroOffset[axis] = (samples > 0) ? sum[axis] / samples : 0;
      m_mpuAngle[axis] = 0;
    }
    m_mpuHasAngle = false;
  }
}

//The angles are worked out the same way as the MPU6050_light library, which the NanoProtoShield used.
void PicoProtoShield::mpuUpdate(){
  if(m_mpuFound){
    float gyro[3];
    if(!mpuReadSensor(m_mpuAcc, gyro, &m_mpuTemp))
      return; //missed one, keep the old values

    unsigned long now = micros();
    float seconds = (now - m_mpuLastUpdate) / 1000000.0f;
    m_mpuLastUpdate = now;

    for(int axis = 0; axis < 3; axis++)
      m_mpuGyro[axis] = gyro[axis] - m_mpuGyroOffset[axis];

    //Gravity always points down, so it says how far the board is tilted
    float x = m_mpuAcc[0], y = m_mpuAcc[1], z = m_mpuAcc[2];
    float upsideDown = (z < 0) ? -1 : 1;
    m_mpuAccAngleX =  atan2f(y, upsideDown * sqrtf(z*z + x*x)) * RAD_TO_DEG;
    m_mpuAccAngleY = -atan2f(x, sqrtf(z*z + y*y)) * RAD_TO_DEG;

    if(!m_mpuHasAngle || seconds > MPU_MAX_GAP) {
      //First reading in a while, so gravity is all there is to go on. It can't see turns around Z.
      m_mpuAngle[0] = m_mpuAccAngleX;
      m_mpuAngle[1] = m_mpuAccAngleY;
      m_mpuHasAngle = true;
      return;
    }

    //The gyro is smooth but drifts. Gravity is jittery but never drifts. Mix them to get the best of both.
    float differenceX = wrapAngle(m_mpuAngle[0] + m_mpuGyro[0] * seconds - m_mpuAccAngleX, 180);
    float differenceY = wrapAngle(m_mpuAngle[1] + upsideDown * m_mpuGyro[1] * seconds - m_mpuAccAngleY, 90);
    m_mpuAngle[0] = wrapAngle(m_mpuAccAngleX + MPU_GYRO_WEIGHT * differenceX, 180);
    m_mpuAngle[1] = wrapAngle(m_mpuAccAngleY + MPU_GYRO_WEIGHT * differenceY, 90);
    m_mpuAngle[2] += m_mpuGyro[2] * seconds;
  }
}

#define MIC_SAMPLES 512         //how many readings to take each time
#define MIC_SAMPLE_MICROS 50    //time between readings, so 20000 readings per second
#define MIC_SAMPLE_RATE (1000000.0f / MIC_SAMPLE_MICROS)
#define MIC_BLOCK 32            //readings are checked for claps in small blocks, because claps are short
#define MIC_LONGEST_WAVE 200    //readings in one wave of the lowest tone, 100 Hz
#define MIC_CLEAR_TONE 0.8f     //how well the waves have to match each other to call it a tone (1 is perfect)

//Finds the top of the curve that goes through three neighboring points. Returns how far it is from the middle one.
static float findPeakOffset(float left, float middle, float right, float *height){
  float bend = left - 2 * middle + right;
  float offset = (bend < 0) ? 0.5f * (left - right) / bend : 0;
  *height = middle - 0.25f * (left - right) * offset;
  return offset;
}

//Finds the pitch of a sound in Hz, or 0 if it isn't a clear tone.
//
//A tone is the same wave over and over. So slide a copy of the sound along itself and see how well it matches.
//Noise never matches, but a tone matches again every time it has moved by exactly one wave.
static float findTone(const int16_t sound[]){
  static float match[MIC_LONGEST_WAVE + 2]; //1 is a perfect match, 0 is nothing alike, -1 is exactly opposite

  long energy = 0;
  for(int i = 0; i < MIC_SAMPLES; i++)
    energy += 2L * sound[i] * sound[i];
  for(int shift = 0; shift < MIC_LONGEST_WAVE + 2; shift++) {
    long sum = 0;
    for(int i = 0; i + shift < MIC_SAMPLES; i++)
      sum += (long)sound[i] * sound[i + shift];
    match[shift] = (energy > 0) ? 2.0f * sum / energy : 0;
    //the next shift has one less reading at each end to compare
    long first = sound[shift], last = sound[MIC_SAMPLES - 1 - shift];
    energy -= first * first + last * last;
  }

  //Every sound matches itself before it has moved much, so skip ahead to where it stops matching
  int start = 1;
  while(start <= MIC_LONGEST_WAVE && match[start] > 0)
    start++;

  float best = 0, height;
  for(int i = start; i <= MIC_LONGEST_WAVE; i++) {
    if(match[i] > match[i - 1] && match[i] >= match[i + 1]) {
      findPeakOffset(match[i - 1], match[i], match[i + 1], &height);
      best = max(best, height);
    }
  }
  if(best < MIC_CLEAR_TONE)
    return 0;

  //It also matches after 2 waves, 3 waves, and so on. The first good match is one wave.
  float wave = 0;
  for(int i = start; i <= MIC_LONGEST_WAVE && wave == 0; i++) {
    if(match[i] > match[i - 1] && match[i] >= match[i + 1]) {
      float offset = findPeakOffset(match[i - 1], match[i], match[i + 1], &height);
      if(height > 0.85f * best)
        wave = i + offset;
    }
  }
  if(wave == 0)
    return 0;

  //High tones only have a few readings per wave. Measuring across many waves gives a more exact answer.
  for(int waves = 2; waves * wave < MIC_LONGEST_WAVE; waves++) {
    int i = lroundf(waves * wave);
    if(match[i - 1] > match[i])
      i--;
    else if(match[i + 1] > match[i])
      i++;
    if(i > MIC_LONGEST_WAVE || match[i] < match[i - 1] || match[i] < match[i + 1])
      break;
    wave = (i + findPeakOffset(match[i - 1], match[i], match[i + 1], &height)) / waves;
  }
  return MIC_SAMPLE_RATE / wave;
}

void PicoProtoShield::micUpdate(){
  static int16_t sound[MIC_SAMPLES];

  //Listen
  long total = 0;
  unsigned long nextTime = micros();
  for(int i = 0; i < MIC_SAMPLES; i++) {
    while((long)(micros() - nextTime) < 0)
      ; //wait for exactly the right time
    nextTime += MIC_SAMPLE_MICROS;
    sound[i] = analogRead(getPin(INDEX_PIN_MIC));
    total += sound[i];
  }

  //Silence reads about half way up. Take that away so sound swings above and below 0.
  int middle = total / MIC_SAMPLES;
  float energy = 0, blockEnergy = 0, loudestBlock = 0;
  for(int i = 0; i < MIC_SAMPLES; i++) {
    sound[i] -= middle;
    blockEnergy += (long)sound[i] * sound[i];
    if(i % MIC_BLOCK == MIC_BLOCK - 1) {
      energy += blockEnergy;
      loudestBlock = max(loudestBlock, blockEnergy);
      blockEnergy = 0;
    }
  }
  m_micLoudness = sqrtf(energy / MIC_SAMPLES) * ANALOG_TO_VOLTAGE;
  loudestBlock  = sqrtf(loudestBlock / MIC_BLOCK) * ANALOG_TO_VOLTAGE;

  m_micTone = (m_micLoudness >= MIC_QUIET) ? findTone(sound) : 0;

  if(m_micTone >= MIC_WHISTLE_LOWEST && m_micTone <= MIC_WHISTLE_HIGHEST)
    m_micWhistleCount++;
  else
    m_micWhistleCount = 0;

  //A clap is a sudden, loud sound that isn't a tone. The first few updates are for learning how loud the room is.
  m_micClap = m_micUpdateCount >= 4 &&
              m_micTone == 0 &&
              loudestBlock >= MIC_CLAP_VOLTAGE &&
              loudestBlock >= m_micBackground * MIC_CLAP_JUMP &&
              millis() - m_micLastClap > MIC_CLAP_GAP;
  if(m_micClap)
    m_micLastClap = millis();

  //Slowly follow how loud the room is. The limit keeps one clap from hiding the next one.
  if(m_micUpdateCount < 4) {
    m_micUpdateCount++;
    m_micBackground = max(m_micBackground, m_micLoudness);
  } else {
    m_micBackground += 0.1f * (min(m_micLoudness, 2 * m_micBackground + 0.01f) - m_micBackground);
  }
}

bool PicoProtoShield::micHearsTone(float hz, float percent){
  return m_micTone > 0 && fabsf(m_micTone - hz) <= hz * percent / 100;
}

void PicoProtoShield::servoWrite(int degrees){
  degrees = constrain(degrees, 0, 180);
  if(!m_servo)
    m_servo = new Servo();
  if(!m_servo->attached())
    m_servo->attach(getPin(INDEX_PIN_SERVO), DEFAULT_MIN_PULSE_WIDTH, DEFAULT_MAX_PULSE_WIDTH, degrees); //go straight there
  m_servo->write(degrees);
}

void PicoProtoShield::servoRelease(){
  if(m_servo)
    m_servo->detach();
}

#define BATTERY_REG_VOLTS      0x02 //2 bytes, high byte first
#define BATTERY_REG_PERCENT    0x04 //whole percent, then 1/256ths of a percent
#define BATTERY_REG_MODE       0x0A
#define BATTERY_MODE_ASLEEP    0b11000000 //both of these bits are on while the gauge sleeps
#define BATTERY_MODE_AWAKE     0b00000000
#define BATTERY_VOLTS_PER_COUNT 0.000305f
#define BATTERY_WAKE_TIME      500  //most milliseconds to wait for the first reading

//The gauge is asleep when a battery is first connected. Wakes it up if it needs it.
//Returns false if the gauge doesn't answer.
bool PicoProtoShield::batteryWake(){
  byte mode;
  if(!i2cReadRegisters(BATTERY_ADDRESS, BATTERY_REG_MODE, &mode, 1))
    return false;
  if((mode & BATTERY_MODE_ASLEEP) != BATTERY_MODE_ASLEEP)
    return true; //already awake

  if(!i2cWriteRegister(BATTERY_ADDRESS, BATTERY_REG_MODE, BATTERY_MODE_AWAKE))
    return false;

  //Wait for its first reading. Until then the voltage is 0 or the percent is more than 100.
  unsigned long startTime = millis();
  while(millis() - startTime < BATTERY_WAKE_TIME) {
    byte raw[3];
    delay(10);
    if(i2cReadRegisters(BATTERY_ADDRESS, BATTERY_REG_VOLTS, raw, 3) && (raw[0] | raw[1]) != 0 && raw[2] <= 100)
      break;
  }
  return true;
}

bool PicoProtoShield::batteryFound(){
  return batteryVolts() > 0;
}

float PicoProtoShield::batteryVolts(){
  byte raw[2];
  if(!batteryWake() || !i2cReadRegisters(BATTERY_ADDRESS, BATTERY_REG_VOLTS, raw, 2))
    return 0;
  return (((raw[0] & 0b00111111) << 8) | raw[1]) * BATTERY_VOLTS_PER_COUNT; //only 14 of the 16 bits are used
}

float PicoProtoShield::batteryPercent(){
  byte raw[2];
  if(!batteryWake() || !i2cReadRegisters(BATTERY_ADDRESS, BATTERY_REG_PERCENT, raw, 2))
    return 0;
  if(raw[0] > 100)
    return 0; //the gauge hasn't worked it out yet
  return min(raw[0] + raw[1] / 256.0f, 100.0f);
}

static PinStatus buttonActionToInterruptType(BUTTON_ACTION ba, bool isRotary){
  if(BUTTON_CHANGED == ba){
    return CHANGE;
  }
  
  if(isRotary){
    if(BUTTON_PRESSED == ba){
      return FALLING;
    }
    return RISING;
  }
  
  if(BUTTON_PRESSED == ba){
    return RISING;
  }
  return FALLING;
}

void PicoProtoShield::setUpButtonInterrupt(void (*buttonEvent)(void), const BUTTON_ACTION ba){
  attachInterrupt(digitalPinToInterrupt(getPin(INDEX_PIN_UP_BUTTON)), buttonEvent, buttonActionToInterruptType(ba, false));
}

void PicoProtoShield::setDownButtonInterrupt(void (*buttonEvent)(void), const BUTTON_ACTION ba){
  attachInterrupt(digitalPinToInterrupt(getPin(INDEX_PIN_DOWN_BUTTON)), buttonEvent, buttonActionToInterruptType(ba, false));
}

void PicoProtoShield::setRightButtonInterrupt(void (*buttonEvent)(void), const BUTTON_ACTION ba){
  attachInterrupt(digitalPinToInterrupt(getPin(INDEX_PIN_RIGHT_BUTTON)), buttonEvent, buttonActionToInterruptType(ba, false));
}

void PicoProtoShield::setLeftButtonInterrupt(void (*buttonEvent)(void), const BUTTON_ACTION ba){
  attachInterrupt(digitalPinToInterrupt(getPin(INDEX_PIN_LEFT_BUTTON)), buttonEvent, buttonActionToInterruptType(ba, false));
}

void PicoProtoShield::setRotaryEncoderButtonInterrupt(void (*buttonEvent)(void), const BUTTON_ACTION ba){
  attachInterrupt(digitalPinToInterrupt(getPin(INDEX_PIN_ROT_ENC_BUTTON)), buttonEvent, buttonActionToInterruptType(ba, true));
}

void PicoProtoShield::clearUpButtonInterrupt(){
  detachInterrupt(digitalPinToInterrupt(getPin(INDEX_PIN_UP_BUTTON)));
}

void PicoProtoShield::clearDownButtonInterrupt(){
  detachInterrupt(digitalPinToInterrupt(getPin(INDEX_PIN_DOWN_BUTTON)));
}

void PicoProtoShield::clearRightButtonInterrupt(){
  detachInterrupt(digitalPinToInterrupt(getPin(INDEX_PIN_RIGHT_BUTTON)));
}

void PicoProtoShield::clearLeftButtonInterrupt(){
  detachInterrupt(digitalPinToInterrupt(getPin(INDEX_PIN_LEFT_BUTTON)));
}

void PicoProtoShield::clearRotaryEncoderButtonInterrupt(){
  detachInterrupt(digitalPinToInterrupt(getPin(INDEX_PIN_ROT_ENC_BUTTON)));
}

int PicoProtoShield::rotaryRead(){
  return s_rotaryEncoderValue;
}

void PicoProtoShield::rotaryWrite(int value){
  s_rotaryEncoderValue = value;
}

void PicoProtoShield::rotaryEnableMomemtum(){
  s_rotaryEncoderHasMomentum = true;
}

void PicoProtoShield::rotaryDisableMomemtum(){
  s_rotaryEncoderHasMomentum = false;
}

bool PicoProtoShield::rotaryGetMomemtum(){
  return s_rotaryEncoderHasMomentum;
}

int incrementValueWithMaxRollover(int value, int max) {
  return (value + 1) % max;
}

int decrementValueWithMaxRollover(int value, int max) {
  if (--value < 0)
    value = max - 1;
  value %= max;
  return value;
}

void initializePinIndexToDefault(byte *iPen) {
  if(iPen){
    iPen[INDEX_PIN_LEFT_BUTTON]    = PIN_DEFAULT_LEFT_BUTTON;
    iPen[INDEX_PIN_RIGHT_BUTTON]   = PIN_DEFAULT_RIGHT_BUTTON;
    iPen[INDEX_PIN_UP_BUTTON]      = PIN_DEFAULT_UP_BUTTON;
    iPen[INDEX_PIN_DOWN_BUTTON]    = PIN_DEFAULT_DOWN_BUTTON;
    iPen[INDEX_PIN_ROT_ENC_BUTTON] = PIN_DEFAULT_ROT_ENC_BUTTON;
    iPen[INDEX_PIN_ROT_ENC_A]      = PIN_DEFAULT_ROT_ENC_A;
    iPen[INDEX_PIN_ROT_ENC_B]      = PIN_DEFAULT_ROT_ENC_B;
    iPen[INDEX_PIN_SHIFT_LATCH]    = PIN_DEFAULT_SHIFT_LATCH;
    iPen[INDEX_PIN_SHIFT_CLOCK]    = PIN_DEFAULT_SHIFT_CLOCK;
    iPen[INDEX_PIN_SHIFT_DATA]     = PIN_DEFAULT_SHIFT_DATA;
    iPen[INDEX_PIN_TEMPERATURE]    = PIN_DEFAULT_TEMPERATURE;
    iPen[INDEX_PIN_RGB_LED]        = PIN_DEFAULT_RGB_LED;
    iPen[INDEX_PIN_POT1]           = PIN_DEFAULT_POT1;
    iPen[INDEX_PIN_POT2]           = PIN_DEFAULT_POT2;
    iPen[INDEX_PIN_POT3]           = PIN_DEFAULT_POT3;
    iPen[INDEX_PIN_PHOTO]          = PIN_DEFAULT_PHOTO;
    iPen[INDEX_PIN_IR_RX]          = PIN_DEFAULT_IR_RX;
    iPen[INDEX_PIN_IR_TX]          = PIN_DEFAULT_IR_TX;
    iPen[INDEX_PIN_I2C_SDA]        = PIN_DEFAULT_I2C_SDA;
    iPen[INDEX_PIN_I2C_SCL]        = PIN_DEFAULT_I2C_SCL;
    iPen[INDEX_PIN_I2S_BCLK]       = PIN_DEFAULT_I2S_BCLK;
    iPen[INDEX_PIN_I2S_LRCLK]      = PIN_DEFAULT_I2S_LRCLK;
    iPen[INDEX_PIN_I2S_DATA]       = PIN_DEFAULT_I2S_DATA;
    iPen[INDEX_PIN_MPU_INT]        = PIN_DEFAULT_MPU_INT;
    iPen[INDEX_PIN_MIC]            = PIN_DEFAULT_MIC;
    iPen[INDEX_PIN_SERVO]          = PIN_DEFAULT_SERVO;
  }
}

//Interrupt Service Routine for the rotary encoder. Runs every time pin A or pin B changes.
//
//Turning the knob one way switches the pins in this order:   A on,  B on,  A off, B off
//Turning it the other way switches them in the other order:  B on,  A on,  B off, A off
//So each change is one step forward or one step backward. When both pins are off again
//the turn is finished, and the direction with the most steps wins.
static void rotaryEncoderIsr() {
  //Which way each change goes. Look it up with the old and new pins: 0b(old A)(old B)(new A)(new B)
  static const int8_t stepTable[16] = {
     0, -1,  1,  0,
     1,  0,  0, -1,
    -1,  0,  0,  1,
     0,  1, -1,  0
  };
  static byte lastPins = 0;
  static int steps = 0;
  static unsigned long lastTurnTime = 0;

  byte pins = (digitalRead(s_rotaryEncoderPinA) == HIGH ? 0b10 : 0) | (digitalRead(s_rotaryEncoderPinB) == HIGH ? 0b01 : 0);
  steps += stepTable[(lastPins << 2) | pins];
  lastPins = pins;

  if(pins != 0)
    return; //still in the middle of a turn

  if(steps >= 2 || steps <= -2) {
    int increment = 1;

    if(s_rotaryEncoderHasMomentum) {
      //The faster it is twisted, the more each turn counts
      unsigned long interval = millis() - lastTurnTime;
      if(interval < 10)
        increment = 5;
      else if(interval < 20)
        increment = 3;
      else if(interval < 50)
        increment = 2;
    }
    lastTurnTime = millis();

    s_rotaryEncoderValue = s_rotaryEncoderValue + (steps > 0 ? increment : -increment);
  }
  steps = 0;
}
