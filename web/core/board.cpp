// The pretend PicoProtoShield. It is wired like the real one: sketches switch pins and talk over I2C, and the
// parts here answer. runtime.js runs it, gives it things to sense, and reads the View below to draw it.
//
// Time is pretend too. Every Arduino function takes a little time, about as long as on a Pico, and
// spend() moves the clock. When the clock reaches the end of the time slice the sketch pauses, right
// where it is, until the page wants more.

#include <Arduino.h>
#include <stdarg.h>
#include <stdio.h>
#include <Adafruit_NeoPixel.h>
#include <DallasTemperature.h>
#include <EEPROM.h>
#include <I2S.h>
#include <IRremote.hpp>
#include <LiquidCrystal_I2C.h>
#include <SPI.h>
#include <Servo.h>
#include <Wire.h>

#define EXPORT(name) extern "C" __attribute__((export_name(#name)))
#define IMPORT(name) extern "C" __attribute__((import_module("env"), import_name(#name)))

IMPORT(sim_yield) void sim_yield();                               // pauses the sketch
IMPORT(sim_ir) void sim_ir(int address, int command);             // the infrared LED sent a code
IMPORT(sim_serial) void sim_serial(int port, int c, int baud);    // a letter left a serial port
IMPORT(sim_full) void sim_full();                                 // stops a sketch that ran out of stack
IMPORT(sim_saved) void sim_saved(const uint8_t *data, int count); // EEPROM.commit()

namespace {

constexpr uint64_t US = 1000, MS = 1000 * US, NEVER = ~0ull;

// Which pin each part is on. This is the board's wiring, so it stays the same whatever a sketch says.
enum Pins {
  ENC_A = 2, ENC_B = 3, BTN_UP = 6, BTN_DOWN = 7, BTN_LEFT = 8, BTN_RIGHT = 9, ENC_PUSH = 13, IR_RX = 14, IR_TX = 15,
  SERVO = 16, LATCH = 17, CLOCK = 18, DATA = 19, TEMP = 20, RGB = 22, LED_PICO = 25, KNOB_1 = 26, KNOB_2 = 27, KNOB_3 = 28,
  PIN_COUNT = 30
};

// What the page draws. Bytes only, so there is no padding to agree on. runtime.js lists the same names.
struct View {
  uint8_t red, left, right;      // the shift registers: the 8 red LEDs and the two digits (0 is lit on the digits)
  uint8_t rgb[8][4];             // red, green, blue, white
  uint8_t oledOn, oledInvert, oledContrast;
  uint8_t lcdUsed, lcdLight;
  uint8_t servoOn, servoAngle;
  uint8_t irOn, picoLed;         // brightness, 0 to 255
  char lcd[2][16];
  uint8_t oled[1024];            // the same layout as the OLED's own memory
} view;

// What the page can change
enum Input { POT1, POT2, POT3, LIGHT, CELSIUS, TILT_X, TILT_Y, TURN_Z, BATTERY, WHISTLE, JP1_LIGHT, JP3_MIC, PAPER, INPUT_COUNT };
float input[INPUT_COUNT] = {0.5f, 0.5f, 0.5f, 0.5f, 21, 0, 0, 0, 80, 0, 0, 0, 0};

// ------------------------------------------------------------ Time, and things that happen by themselves

struct Event {
  uint64_t at;
  enum Kind : uint8_t { Pin, Letter, Code } kind;
  uint8_t which, value;
  uint32_t extra;
};
Event events[512];
int eventCount = 0;

uint64_t now = 0, sliceEnd = NEVER, wake = NEVER, nextAudio = NEVER;
bool inInterrupt = false, masked = false;
I2S *speaker = nullptr;

void setWake() {
  wake = sliceEnd;
  if (inInterrupt || masked) return;
  if (nextAudio < wake) wake = nextAudio;
  for (int i = 0; i < eventCount; i++)
    if (events[i].at < wake) wake = events[i].at;
}

void addEvent(uint64_t at, Event::Kind kind, uint8_t which, uint8_t value, uint32_t extra = 0) {
  if (eventCount == 512) return;
  events[eventCount++] = {at, kind, which, value, extra};
  setWake();
}

struct PinState {
  uint8_t mode = INPUT, out = 0, in = 0, change = 0; // change: which kind of change calls the function
  int pwm = -1;
  void (*call)() = nullptr;
  void (*callParam)(void *) = nullptr;
  void *param = nullptr;
} pins[PIN_COUNT];

void changeInput(int n, uint8_t level) {
  PinState &p = pins[n];
  if (p.in == level) return;
  p.in = level;
  bool wanted = p.change == CHANGE || p.change == (level ? RISING : FALLING);
  if (p.mode == OUTPUT || !wanted) return;
  if (p.call) p.call();
  else if (p.callParam) p.callParam(p.param);
}

void happen(const Event &e) {
  if (e.kind == Event::Pin) changeInput(e.which, e.value);
  else if (e.kind == Event::Letter) (e.which ? Serial1 : Serial).arrive(e.value, e.extra);
  else IrReceiver.arrive(e.extra, e.value);
}

void service() {
  while (!inInterrupt && !masked) {
    int first = -1;
    for (int i = 0; i < eventCount; i++)
      if (events[i].at <= now && (first < 0 || events[i].at < events[first].at)) first = i;
    bool audio = nextAudio <= now && (first < 0 || nextAudio <= events[first].at);
    if (first < 0 && !audio) break;
    inInterrupt = true;
    if (audio) {
      nextAudio += speaker->blockTime();
      speaker->playBlock();
    } else {
      Event e = events[first];
      for (int i = first + 1; i < eventCount; i++) events[i - 1] = events[i]; // keeps the order
      eventCount--;
      happen(e);
    }
    inInterrupt = false;
    now += US;
  }
  if (now >= sliceEnd) sim_yield();
  setWake();
}

inline void spend(uint32_t ns) {
  now += ns;
  if (now >= wake) service();
}

void wait(uint64_t ns) {
  uint64_t end = now + ns;
  while (now < end) {
    if (wake > now) now = min(end, wake);
    if (now >= wake) service();
  }
}

uint32_t noise = 0x2545F491; // a different start each time comes from the page
uint32_t rollDice() {
  noise ^= noise << 13;
  noise ^= noise >> 17;
  noise ^= noise << 5;
  return noise;
}
float jitter() { return (rollDice() & 0xFFFF) / 32768.0f - 1; } // -1 to 1

// ------------------------------------------------------------ Shift registers

uint32_t chain = 0;

void shiftPins(int pin, bool rising) {
  if (!rising) return;
  if (pin == CLOCK) chain = chain << 1 | (pins[DATA].out ? 1 : 0);
  if (pin == LATCH) view.red = chain, view.left = chain >> 8, view.right = chain >> 16;
}

// ------------------------------------------------------------ Microphone

uint64_t clapAt = NEVER;

float microphone() {
  float volts = 1.65f + 0.004f * jitter();
  if (input[WHISTLE] > 0) volts += 0.45f * sinf(TWO_PI * fmod(now * 1e-9 * input[WHISTLE], 1.0));
  if (now >= clapAt && now - clapAt < 120 * MS) volts += 1.5f * jitter() * expf(-(float)(now - clapAt) / (18 * MS));
  return volts;
}

// ------------------------------------------------------------ OLED screen (SSD1306)

struct Oled {
  uint8_t command = 0, have = 0, args[6];
  uint8_t mode = 2, column = 0, page = 0, columnFrom = 0, columnTo = 127, pageFrom = 0, pageTo = 7;

  static int argsFor(uint8_t c) {
    if (c == 0x26 || c == 0x27) return 6;
    if (c == 0x29 || c == 0x2A) return 5;
    if (c == 0x21 || c == 0x22 || c == 0xA3) return 2;
    if (c == 0x20 || c == 0x81 || c == 0x8D || c == 0xA8 || c == 0xD3 || c == 0xD5 || c == 0xD9 || c == 0xDA || c == 0xDB) return 1;
    return 0;
  }
  void give(uint8_t b) {
    if (have < argsFor(command)) args[have++] = b;
    else command = b, have = 0;
    if (have < argsFor(command)) return;
    uint8_t c = command;
    if (c < 0x10) column = (column & 0xF0) | c;
    else if (c < 0x20) column = (column & 0x0F) | (c & 7) << 4;
    else if (c == 0x20) mode = args[0] & 3;
    else if (c == 0x21) column = columnFrom = args[0] & 127, columnTo = args[1] & 127;
    else if (c == 0x22) page = pageFrom = args[0] & 7, pageTo = args[1] & 7;
    else if (c == 0x81) view.oledContrast = args[0];
    else if (c == 0xA6 || c == 0xA7) view.oledInvert = c & 1;
    else if (c == 0xAE || c == 0xAF) view.oledOn = c & 1;
    else if (c >= 0xB0 && c <= 0xB7) page = c & 7;
    command = have = 0;
  }
  void draw(uint8_t b) {
    view.oled[page * 128 + column] = b;
    if (mode == 2) {
      column = (column + 1) & 127;
    } else if (mode == 0) {
      if (column++ == columnTo) column = columnFrom, page = page == pageTo ? pageFrom : (page + 1) & 7;
    } else if (page++ == pageTo) {
      page = pageFrom, column = column == columnTo ? columnFrom : (column + 1) & 127;
    }
    page &= 7, column &= 127;
  }
  void write(const uint8_t *data, int count) {
    if (!count) return;
    for (int i = 1; i < count; i++) data[0] & 0x40 ? draw(data[i]) : give(data[i]);
  }
} oled;

// ------------------------------------------------------------ Motion sensor (LSM6DSV)

struct Motion {
  uint8_t regs[128] = {}, at = 0;
  float angle[3] = {}, speed[3] = {}; // degrees, and degrees per second
  uint64_t last = 0;
  const float error[3] = {0.8f, -0.5f, 0.3f}; // a real gyro is never quite 0 when it is still

  Motion() { reset(); }
  void reset() {
    memset(regs, 0, sizeof regs);
    regs[0x0F] = 0x70;
    regs[0x12] = 0x44;
  }
  // The page says where the board should be. Turn it there smoothly, like hands would.
  void move() {
    for (; last + 2 * MS <= now; last += 2 * MS) {
      if (now - last > 3000 * MS) last = now - 3000 * MS;
      for (int i = 0; i < 3; i++) {
        speed[i] = constrain((input[TILT_X + i] - angle[i]) * 10, -400.0f, 400.0f);
        angle[i] += speed[i] * 0.002f;
      }
    }
  }
  void put(int reg, float value) {
    int16_t v = constrain(lroundf(value), -32768L, 32767L);
    regs[reg] = v, regs[reg + 1] = v >> 8;
  }
  void measure() {
    move();
    put(0x20, (input[CELSIUS] - 25) * 256);
    float perDegree = 1 / (0.004375f * (1 << min(regs[0x15] & 7, 4))); // what one count means depends on the range
    float perG = 1 / (0.000061f * (1 << (regs[0x17] & 3)));
    // Each axis reads how steeply it points up. Lying flat, that is all on Z.
    float x = -sinf(angle[1] * DEG_TO_RAD), y = sinf(angle[0] * DEG_TO_RAD), z = sqrtf(max(0.0f, 1 - x * x - y * y));
    float size = sqrtf(x * x + y * y + z * z), up[3] = {x / size, y / size, z / size};
    for (int i = 0; i < 3; i++) {
      put(0x22 + 2 * i, regs[0x11] & 15 ? (speed[i] + error[i] + 0.15f * jitter()) * perDegree : 0);
      put(0x28 + 2 * i, regs[0x10] & 15 ? (up[i] + 0.003f * jitter()) * perG : 0);
    }
  }
  void write(const uint8_t *data, int count) {
    if (!count) return;
    at = data[0] & 127;
    for (int i = 1; i < count; i++, at = (at + 1) & 127) {
      if (at == 0x12 && data[i] & 1) reset();
      else if (at != 0x0F && at < 0x1E) regs[at] = data[i];
    }
  }
  void read(uint8_t *data, int count) {
    if (at >= 0x1E && at < 0x2E) measure();
    for (int i = 0; i < count; i++, at = (at + 1) & 127) data[i] = regs[at];
  }
} motion;

// ------------------------------------------------------------ Battery gauge (CW2015)

struct Gauge {
  uint8_t mode = 0xC0, at = 0; // asleep until the sketch wakes it
  uint64_t awake = 0;

  void write(const uint8_t *data, int count) {
    if (count) at = data[0];
    if (count > 1 && at == 0x0A) {
      if ((mode & 0xC0) == 0xC0 && (data[1] & 0xC0) != 0xC0) awake = now + 200 * MS;
      mode = data[1];
    }
  }
  void read(uint8_t *data, int count) {
    bool ready = (mode & 0xC0) != 0xC0 && now >= awake;
    float full = input[BATTERY];
    // Roughly how a lithium battery's voltage falls: quickly, then slowly, then quickly again
    float volts = 3.3f + 0.35f * (1 - expf(-full / 6)) + 0.0045f * full + 0.1f * powf(full / 100, 6);
    int v = ready ? volts / 0.000305f : 0, p = ready ? full * 256 : 255 * 256;
    for (int i = 0; i < count; i++, at++)
      data[i] = at == 0 ? 0x73 : at == 2 ? v >> 8 : at == 3 ? v : at == 4 ? p >> 8 : at == 5 ? p : at == 0x0A ? mode : 0;
  }
} gauge;

bool answers(uint8_t address) { return address == 0x3C || address == 0x6A || (address == 0x62 && input[BATTERY] >= 0); }

// ------------------------------------------------------------ Sound on its way to the page

int16_t sound[8192];
int soundCount = 0, soundRate = 32000;

uint64_t irBusyUntil = 0;

void showPin(int n) {
  PinState &p = pins[n];
  int bright = p.mode != OUTPUT ? 0 : p.pwm >= 0 ? p.pwm : p.out ? 255 : 0;
  if (n == IR_TX) view.irOn = bright;
  if (n == LED_PICO) view.picoLed = bright;
}

bool real(int pin) { return pin >= 0 && pin < PIN_COUNT; }

} // namespace

// ------------------------------------------------------------ Arduino functions

SimSerial Serial(0), Serial1(1);
RP2040 rp2040;
TwoWire Wire;
SPIClass SPI;
EEPROMClass EEPROM;
IRrecv IrReceiver;
IRsend IrSender;

extern "C" {

void pinMode(pin_size_t n, PinMode mode) {
  spend(200);
  if (!real(n)) return;
  pins[n].mode = mode;
  pins[n].pwm = -1;
  // Every pin with a part on it is driven by that part. Only a spare pin follows its pull-up.
  if (n == SERVO || n < 2) pins[n].in = mode == INPUT_PULLUP;
  showPin(n);
}
void digitalWrite(pin_size_t n, PinStatus status) {
  spend(120);
  if (!real(n)) return;
  bool on = status != LOW, rising = on && !pins[n].out;
  pins[n].out = on;
  pins[n].pwm = -1;
  if (pins[n].mode == OUTPUT) shiftPins(n, rising);
  if (n == IR_TX || n == LED_PICO) showPin(n);
}
PinStatus digitalRead(pin_size_t n) {
  spend(120);
  if (!real(n)) return LOW;
  return (pins[n].mode == OUTPUT ? pins[n].out : pins[n].in) ? HIGH : LOW;
}

static int adcBits = 10, pwmTop = 255;
void analogReadResolution(int bits) { adcBits = constrain(bits, 1, 16); }
int analogRead(pin_size_t n) {
  spend(2500);
  float volts = 0;
  if (n == KNOB_1) volts = input[POT1] * 3.3f;
  else if (n == KNOB_2) volts = input[JP3_MIC] ? microphone() : input[POT2] * 3.3f;
  else if (n == KNOB_3) volts = input[input[JP1_LIGHT] ? LIGHT : POT3] * 3.3f;
  int reading = constrain((int)(volts / 3.3f * 4096), 0, 4095); // the Pico measures in 12 bits
  return adcBits > 12 ? reading << (adcBits - 12) : reading >> (12 - adcBits);
}
void analogReference(uint8_t) {}
void analogWriteFreq(uint32_t) {}
void analogWriteRange(uint32_t top) { pwmTop = max(top, 1u); }
void analogWriteResolution(int bits) { pwmTop = (1 << constrain(bits, 1, 16)) - 1; }
void analogWrite(pin_size_t n, int value) {
  spend(1000);
  if (!real(n)) return;
  pins[n].mode = OUTPUT;
  pins[n].pwm = constrain(value, 0, pwmTop) * 255 / pwmTop;
  showPin(n);
}

unsigned long micros() { spend(300); return now / US; }
unsigned long millis() { spend(300); return now / MS; }
uint32_t time_us_32() { return micros(); }
uint64_t time_us_64() { spend(300); return now / US; }
void delay(unsigned long ms) { wait(ms * MS); }
void delayMicroseconds(unsigned int us) { wait(us * US); }
void yield() { spend(1000); }

void interrupts() { masked = false; setWake(); }
void noInterrupts() { masked = true; setWake(); }
uint32_t save_and_disable_interrupts() { uint32_t was = masked; noInterrupts(); return was; }
void restore_interrupts(uint32_t was) { if (!was) interrupts(); }

void attachInterrupt(pin_size_t n, voidFuncPtr call, PinStatus change) {
  if (real(n)) pins[n].call = call, pins[n].callParam = nullptr, pins[n].change = change;
}
void attachInterruptParam(pin_size_t n, voidFuncPtrParam call, PinStatus change, void *param) {
  if (real(n)) pins[n].call = nullptr, pins[n].callParam = call, pins[n].change = change, pins[n].param = param;
}
void detachInterrupt(pin_size_t n) {
  if (real(n)) pins[n].call = nullptr, pins[n].callParam = nullptr, pins[n].change = 0;
}

void shiftOut(pin_size_t data, pin_size_t clock, BitOrder order, uint8_t value) {
  for (int i = 0; i < 8; i++) {
    digitalWrite(data, (value >> (order == LSBFIRST ? i : 7 - i) & 1) ? HIGH : LOW);
    digitalWrite(clock, HIGH);
    digitalWrite(clock, LOW);
  }
}
uint8_t shiftIn(pin_size_t data, pin_size_t clock, BitOrder order) {
  uint8_t value = 0;
  for (int i = 0; i < 8; i++) {
    digitalWrite(clock, HIGH);
    if (digitalRead(data)) value |= 1 << (order == LSBFIRST ? i : 7 - i);
    digitalWrite(clock, LOW);
  }
  return value;
}

// Called at every step of a sketch's own code (see editor/recipe.js), so even "while(!pressed);" takes time.
// A function that keeps calling itself fills the stack, which is caught here before it does any harm.
extern "C" char __stack_low;
void __sanitizer_cov_trace_pc() {
  if ((char *)__builtin_frame_address(0) < &__stack_low + 4096) sim_full();
  spend(20);
}

char *ultoa(unsigned long value, char *text, int base) {
  char backwards[33];
  int count = 0;
  do backwards[count++] = "0123456789abcdefghijklmnopqrstuvwxyz"[value % base];
  while (value /= base);
  for (int i = 0; i < count; i++) text[i] = backwards[count - 1 - i];
  text[count] = 0;
  return text;
}
char *ltoa(long value, char *text, int base) {
  if (value >= 0 || base != 10) return ultoa(value, text, base);
  text[0] = '-';
  ultoa(-(unsigned long)value, text + 1, base);
  return text;
}
char *itoa(int value, char *text, int base) { return ltoa(value, text, base); }
char *utoa(unsigned value, char *text, int base) { return ultoa(value, text, base); }

} // extern "C"

unsigned long pulseIn(uint8_t n, uint8_t state, unsigned long timeout) {
  unsigned long start = micros(), from;
  while (digitalRead(n) == state) if (micros() - start > timeout) return 0;
  while (digitalRead(n) != state) if (micros() - start > timeout) return 0;
  from = micros();
  while (digitalRead(n) == state) if (micros() - start > timeout) return 0;
  return micros() - from;
}
unsigned long pulseInLong(uint8_t n, uint8_t state, unsigned long timeout) { return pulseIn(n, state, timeout); }

// tone() and noTone() are left out: the speaker needs digital sound. mistakes.js says to use speakerTone().

float analogReadTemp(float) { return input[CELSIUS] + 5; }

void randomSeed(unsigned long seed) { if (seed) srand(seed); }
long random(long top) { return top ? rand() % top : 0; }
long random(long low, long high) { return low >= high ? low : random(high - low) + low; }

uint32_t RP2040::hwrand32() { return rollDice(); }

// ------------------------------------------------------------ Parts with their own library

void SimSerial::begin(unsigned long baud) { on_ = true; baud_ = baud; }
int SimSerial::available() { spend(200); return (uint8_t)(head_ - tail_); }
int SimSerial::read() { spend(200); return head_ == tail_ ? -1 : waiting_[tail_++]; }
int SimSerial::peek() { return head_ == tail_ ? -1 : waiting_[tail_]; }
size_t SimSerial::write(uint8_t c) {
  if (!on_) return 0;
  if (port_) wait(10 * 1000000000ull / baud_); // each letter is 10 bits long on the wire
  else spend(500);
  sim_serial(port_, c, baud_);
  return 1;
}
void SimSerial::arrive(uint8_t c, uint32_t baud) {
  if (!on_ || (uint8_t)(head_ - tail_) == 255) return;
  waiting_[head_++] = port_ && baud != baud_ ? c ^ 0xA5 : c; // different speeds only give nonsense
}
size_t SimSerial::printf(const char *format, ...) {
  char text[256];
  va_list args;
  va_start(args, format);
  vsnprintf(text, sizeof text, format, args);
  va_end(args);
  return print(text);
}

void TwoWire::takeTime(int bytes) { wait((bytes + 1) * 9 * 1000000000ull / hz_); }
void TwoWire::beginTransmission(uint8_t address) { address_ = address, count_ = 0; }
size_t TwoWire::write(uint8_t b) {
  if (count_ == sizeof buffer_) return 0;
  buffer_[count_++] = b;
  return 1;
}
size_t TwoWire::write(const uint8_t *data, size_t count) {
  size_t i = 0;
  while (i < count && write(data[i])) i++;
  return i;
}
uint8_t TwoWire::endTransmission(bool) {
  got_ = at_ = 0;
  if (!wired() || !answers(address_)) { takeTime(0); return 2; }
  takeTime(count_);
  if (address_ == 0x3C) oled.write(buffer_, count_);
  else if (address_ == 0x6A) motion.write(buffer_, count_);
  else gauge.write(buffer_, count_);
  return 0;
}
size_t TwoWire::requestFrom(uint8_t address, size_t count, bool) {
  got_ = at_ = 0;
  if (!wired() || !answers(address)) { takeTime(0); return 0; }
  got_ = min(count, sizeof buffer_);
  takeTime(got_);
  memset(buffer_, 0, got_);
  if (address == 0x6A) motion.read(buffer_, got_);
  else if (address == 0x62) gauge.read(buffer_, got_);
  return got_;
}

bool Adafruit_NeoPixel::rp2040claimPIO() { pio = this; return true; }
void Adafruit_NeoPixel::rp2040releasePIO() { pio = nullptr; }
void Adafruit_NeoPixel::rp2040Show(uint8_t *data, uint32_t count) {
  if (pin != RGB) return;
  static const uint8_t order[4] = {1, 0, 2, 3}; // each LED takes green, red, blue, white
  for (uint32_t i = 0; i < count && i < sizeof view.rgb; i++) view.rgb[i / 4][order[i % 4]] = data[i];
  wait(count * 10 * US);
}

bool I2S::setBuffers(size_t buffers, size_t words, int32_t) {
  if (on_) return false;
  block_ = words, size_ = buffers * words;
  return true;
}
bool I2S::begin() {
  if (on_) return false;
  ring_ = (int16_t(*)[2])calloc(size_, 4);
  on_ = true, used_ = first_ = 0;
  if (bclk_ != 10 || data_ != 12) return true; // it runs, but no speaker is connected there
  speaker = this;
  soundRate = rate_;
  nextAudio = now + blockTime();
  setWake();
  return true;
}
bool I2S::end() {
  if (!on_) return true;
  if (speaker == this) speaker = nullptr, nextAudio = NEVER, setWake();
  free(ring_);
  on_ = false;
  return true;
}
void I2S::playBlock() {
  for (int i = 0; i < block_; i++) {
    int mixed = 0;
    if (used_) mixed = (ring_[first_][0] + ring_[first_][1]) / 2, first_ = (first_ + 1) % size_, used_--;
    if (soundCount < 8192) sound[soundCount++] = mixed;
  }
  if (callback_) callback_();
}
size_t I2S::write16(int16_t left, int16_t right) {
  if (!on_) return 0;
  while (used_ == size_) {
    if (inInterrupt || speaker != this) return 0;
    spend(1000);
  }
  int at = (first_ + used_++) % size_;
  ring_[at][0] = left, ring_[at][1] = right;
  return 1;
}
size_t I2S::write(int16_t sample) {
  if (haveLeft_ && !write16(left_, sample)) return 0;
  left_ = sample;
  haveLeft_ = !haveLeft_;
  return 1;
}
size_t I2S::write(const uint8_t *data, size_t bytes) {
  size_t done = 0;
  for (; done + 4 <= bytes && used_ < size_; done += 4) {
    int16_t pair[2];
    memcpy(pair, data + done, 4);
    write16(pair[0], pair[1]);
  }
  return done;
}

int Servo::attach(pin_size_t pin, int min, int max, int value) {
  pin_ = pin, min_ = min, max_ = max, on_ = true;
  write(value);
  return 1;
}
void Servo::detach() {
  on_ = false;
  if (pin_ == SERVO) view.servoOn = false;
}
void Servo::write(int value) { writeMicroseconds(value < 200 ? map(constrain(value, 0, 180), 0, 180, min_, max_) : value); }
void Servo::writeMicroseconds(int us) {
  spend(1000);
  us_ = constrain(us, min_, max_);
  if (on_ && pin_ == SERVO) view.servoOn = true, view.servoAngle = read();
}

void EEPROMClass::begin(size_t size) { size_ = min(size, sizeof data_); }
bool EEPROMClass::commit() {
  wait(50 * MS); // about how long wiping a piece of flash memory takes
  sim_saved(data_, size_);
  return size_ > 0;
}

void DallasTemperature::begin() {
  wait(15 * MS);
  found_ = wire_->pin == TEMP;
}
void DallasTemperature::requestTemperatures() {
  wait(3 * MS);
  started_ = millis();
  if (wait_ && found_) wait(conversionTime() * MS);
  reading_ = floorf(input[CELSIUS] * (1 << (bits_ - 8)) + 0.5f) / (1 << (bits_ - 8));
}
float DallasTemperature::getTempCByIndex(uint8_t index) {
  wait(10 * MS);
  return found_ && index == 0 ? reading_ : DEVICE_DISCONNECTED_C;
}

void LiquidCrystal_I2C::init() { view.lcdUsed = true; clear(); }
void LiquidCrystal_I2C::clear() { memset(view.lcd, ' ', sizeof view.lcd); column_ = row_ = 0; wait(3 * MS); }
void LiquidCrystal_I2C::setCursor(uint8_t column, uint8_t row) { column_ = column, row_ = min(row, rows_ - 1); wait(300 * US); }
void LiquidCrystal_I2C::backlight() { view.lcdLight = true; }
void LiquidCrystal_I2C::noBacklight() { view.lcdLight = false; }
size_t LiquidCrystal_I2C::write(uint8_t c) {
  if (row_ < 2 && column_ < 16) view.lcd[row_][column_] = c;
  column_++;
  wait(600 * US);
  return 1;
}

#define IR_CODE_TIME (68 * MS) // how long one code takes to send

void IRrecv::arrive(uint16_t address, uint8_t command) {
  // It can't hear while its own board is sending, or before the last code has been read
  if (!on_ || have_ || pin_ != IR_RX) return;
  unsigned long time = now / MS;
  bool repeat = address == lastAddress_ && command == lastCommand_ && time - lastTime_ < 68 + 110 && lastTime_;
  decodedIRData = {NEC, address, command, 0, 32, (uint8_t)(repeat ? IRDATA_FLAGS_IS_REPEAT : 0), 68, (uint32_t)command << 16 | address};
  lastAddress_ = address, lastCommand_ = command, lastTime_ = time;
  have_ = true;
}
void IRsend::sendNEC(uint16_t address, uint16_t command, int_fast8_t repeats) {
  if (pin_ != IR_TX) return;
  for (int i = 0; i <= repeats; i++) {
    irBusyUntil = now + IR_CODE_TIME;
    view.irOn = 255;
    wait(IR_CODE_TIME);
    view.irOn = 0;
    if (input[PAPER]) IrReceiver.arrive(address, command);
    sim_ir(address, command);
    if (i < repeats) wait(40 * MS);
  }
}

// ------------------------------------------------------------ What the page can do

EXPORT(sim_view) View *sim_view() { return &view; }
EXPORT(sim_view_size) int sim_view_size() { return sizeof view; }
EXPORT(sim_time) double sim_time() { return now / 1e6; } // milliseconds
EXPORT(sim_until) void sim_until(double ms) { sliceEnd = ms * 1e6; setWake(); }
EXPORT(sim_set) void sim_set(int which, float value) { if (which >= 0 && which < INPUT_COUNT) input[which] = value; }
EXPORT(sim_seed) void sim_seed(uint32_t seed) { noise = seed | 1; }

EXPORT(sim_press) void sim_press(int button, int down) {
  static const uint8_t pin[] = {BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, ENC_PUSH};
  static uint64_t downAt[5];
  if (down) downAt[button] = now;
  // Even the quickest tap lasts long enough for a sketch to see
  uint64_t at = down ? now : max(now, downAt[button] + 40 * MS);
  addEvent(at, Event::Pin, pin[button], (button == 4) != !!down);
}
EXPORT(sim_turn) void sim_turn(int clicks) {
  static uint64_t last = 0;
  bool forward = clicks > 0;
  for (clicks = min(abs(clicks), 24); clicks > 0 && eventCount < 400; clicks--)
    for (int i = 0; i < 4; i++) {
      last = max(last, now) + 1200 * US;
      addEvent(last, Event::Pin, (i % 2 == 0) == forward ? ENC_A : ENC_B, i < 2);
    }
}
EXPORT(sim_clap) void sim_clap() { clapAt = now; }
// A code from a remote or another board, which has just finished arriving. Two at once spoil each other.
EXPORT(sim_code) void sim_code(int address, int command) {
  if (now >= irBusyUntil) addEvent(now, Event::Code, 0, command, address);
}
EXPORT(sim_letter) void sim_letter(int port, int c, int baud) { addEvent(now, Event::Letter, port, c, baud); }
EXPORT(sim_eeprom) uint8_t *sim_eeprom() { return &EEPROM[0]; }
EXPORT(sim_sound) int16_t *sim_sound() { return sound; }
EXPORT(sim_sound_rate) int sim_sound_rate() { return soundRate; }
EXPORT(sim_sound_take) int sim_sound_take() { int count = soundCount; soundCount = 0; return count; }

// The sketch's stack is kept here while it is paused. The size goes first, as Asyncify expects.
static struct { void *at, *end; char room[16384]; } paused;
EXPORT(sim_paused) void *sim_paused() {
  paused.at = paused.room;
  paused.end = paused.room + sizeof paused.room;
  return &paused;
}

EXPORT(sim_main) void sim_main() {
  setup();
  for (;;) {
    loop();
    spend(500);
  }
}

// The state every board starts in, before the sketch's own global objects are made
__attribute__((constructor(101))) static void powerOn() {
  pins[ENC_PUSH].in = pins[IR_RX].in = pins[TEMP].in = 1;
  memset(&EEPROM[0], 0xFF, 4096);
  view.left = view.right = 0xFF;
}
