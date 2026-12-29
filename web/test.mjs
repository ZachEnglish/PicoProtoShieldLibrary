// Runs every example on the pretend board, does what its instructions say, and checks what happens.
// Run after build.mjs with: npm test. Add a sketch's name to run just that one.

import assert from 'node:assert/strict';
import fs from 'node:fs';
import { gunzipSync } from 'node:zlib';

const here = (f) => fs.readFileSync(new URL(f, import.meta.url), 'utf8');
const Board = new Function(`${here('page/runtime.js')};return Board`)();
const SKETCHES = new Function(`${here('dist/sketches.js')};return SKETCHES`)();
const FONT = here('libraries/Adafruit_GFX/src/glcdfont.c').match(/font\[\]\s*PROGMEM\s*=\s*\{([\s\S]*?)\};/)[1].match(/0x[0-9A-Fa-f]{2}/g).map(Number);
const LETTERS = new Map();
for (let c = 126; c >= 32; c--) LETTERS.set(FONT.slice(c * 5, c * 5 + 5).join(), String.fromCharCode(c));

// Reads the OLED like a person would. size is what the sketch gave to oledSetTextSize().
function screen(view, size = 1) {
  const dot = (x, y) => view.oled[(y >> 3) * 128 + x] >> (y & 7) & 1;
  const lines = [];
  for (let y = 0; y + 8 * size <= 64; y += 8 * size) {
    let line = '';
    for (let x = 0; x + 6 * size <= 128; x += 6 * size) {
      const columns = [0, 1, 2, 3, 4].map((i) => [0, 1, 2, 3, 4, 5, 6, 7].reduce((b, j) => b | dot(x + i * size, y + j * size) << j, 0));
      line += LETTERS.get(columns.join()) ?? '?';
    }
    lines.push(line.trimEnd());
  }
  return lines.join('\n').trimEnd();
}
const digit = (b) => ['0111111', '0000110', '1011011', '1001111', '1100110', '1101101', '1111101', '0000111', '1111111', '1101111']
  .indexOf((~b & 127).toString(2).padStart(7, '0'));
const number = (v) => digit(v.left) * 10 + digit(v.right) + (~v.right & 128 ? 100 : 0) + (~v.left & 128 ? 100 : 0);

class Tester {
  static async start(name, inputs = {}, saved) {
    const t = new Tester();
    t.printed = '', t.codes = [], t.sent = [], t.sound = [], t.friends = [];
    t.board = await Board.start(gunzipSync(Buffer.from(SKETCHES[name].wasm, 'base64')), {
      ir: (a, c) => { t.codes.push([a, c]); t.friends.forEach((f) => f.board.code(a, c)); },
      serial: (port, c, baud) => { if (port) { t.sent.push(c); t.friends.forEach((f) => f.board.letter(1, c, baud)); } else t.printed += String.fromCharCode(c); },
      saved: (b) => { t.saved = b; },
    }, { inputs, saved, seed: 12345 });
    return t;
  }
  run(ms) {
    const all = [this, ...this.friends], end = this.board.time + ms;
    for (let at = this.board.time; at < end;) {
      at = Math.min(at + 4, end);
      for (const t of all) t.board.runUntil(at), t.sound.push(...t.board.sound());
    }
    return this;
  }
  tap(button, ms = 60) { this.board.press(button, true); this.run(ms); this.board.press(button, false); return this.run(60); }
  turn(clicks) { this.board.turn(clicks); return this.run(Math.abs(clicks) * 5 + 60); }
  get view() { return this.board.view(); }
  text(size) { return screen(this.view, size); }
  rgb(i = 0) { return [...this.view.rgb.slice(i * 4, i * 4 + 4)]; }
  // The pitch of what the speaker played during the next moment, or 0 for silence
  pitch(ms = 200) {
    this.sound.length = 0;
    this.run(ms);
    const s = this.sound, loud = Math.max(...s.map(Math.abs));
    if (loud < 200) return 0;
    let ups = 0, first = 0, last = 0;
    for (let i = 1; i < s.length; i++) if (s[i - 1] < 0 && s[i] >= 0) { if (!ups++) first = i; last = i; }
    return (ups - 1) * 32000 / (last - first);
  }
}
const near = (a, b, by, what) => assert(Math.abs(a - b) <= by, `${what ?? 'value'} is ${a}, expected about ${b}`);
const has = (text, part) => assert(text.includes(part), `expected "${part}" on the screen, which says:\n${text}`);
const go = (name, inputs, saved) => Tester.start(name, inputs, saved);

const TESTS = {
  async AnalogToRGB() {
    const t = await go('AnalogToRGB', { pot1: 1, pot2: 0, pot3: 0 });
    const [r, g, b] = t.run(100).rgb();
    assert(r > 20 && g < 3 && b < 3, `${[r, g, b]}`);
    t.board.set('pot1', 0); t.board.set('pot3', 1);
    assert(t.run(100).rgb(7)[2] > 20);
  },
  async AnimateBitmap() {
    const t = await go('AnimateBitmap');
    const one = t.run(500).view.oled.join(), two = t.run(500).view.oled.join();
    assert.notEqual(one, two);
  },
  async BatteryLevel() {
    const t = await go('BatteryLevel', { battery: 50 });
    has(t.run(800).text(), 'Percent: 50');
    assert.equal(t.view.red, 0b1111);
    t.board.set('battery', -1);
    has(t.run(1500).text(), 'No battery found');
  },
  async BeatMaker() {
    const t = await go('BeatMaker', { pot1: 1 });
    t.run(300);
    assert(t.pitch(400) > 0);
    t.tap('down');
    t.run(200);
    assert.equal(t.pitch(500), 0);
    t.turn(3).tap('right');
    assert.equal(number(t.view), 4);
    const seen = new Set();
    for (let i = 0; i < 30; i++) seen.add(t.run(37).view.red);
    assert(seen.has(0b1000), [...seen].join());
  },
  async BoardToBoard() {
    const a = await go('BoardToBoard'), b = await go('BoardToBoard');
    a.friends = [b], b.friends = [];
    a.run(200).turn(12).run(100);
    has(a.text(3), '12');
    a.tap('right', 200).run(100);
    assert.equal(number(b.view), 12);
  },
  async ButtonPiano() {
    const t = await go('ButtonPiano');
    t.run(200);
    assert.equal(t.pitch(), 0);
    for (const [button, hz] of [['left', 262], ['down', 294], ['up', 330], ['right', 392]]) {
      t.board.press(button, true);
      t.run(100);
      near(t.pitch(), hz, 5, button);
      t.board.press(button, false);
      t.run(100);
    }
    assert.equal(t.pitch(), 0);
  },
  async ClapLights() {
    const t = await go('ClapLights', { jp3Mic: 1 });
    t.run(1000);
    assert.equal(t.rgb()[0], 0);
    for (const on of [true, false, true, false]) {
      t.board.clap();
      assert.equal(t.run(800).rgb()[0] > 0, on);
    }
  },
  async CountTwists() {
    const t = await go('CountTwists');
    assert.equal(number(t.run(100).turn(5).view), 5);
    assert.equal(number(t.turn(-2).view), 3);
    for (let i = 0; i < 6; i++) t.turn(20);
    assert.equal(number(t.view), 123);
  },
  async CountTwistsMomentumOLED() {
    const t = await go('CountTwistsMomentumOLED');
    has(t.run(200).turn(10).run(100).text(), 'Value: 10');
    has(t.tap('push').run(100).text(), 'Momemtum: On');
    const value = +/Value: (\d+)/.exec(t.turn(10).run(100).text())[1];
    assert(value > 30, `${value}`);
  },
  async CountTwistsWith1602LCD() {
    const t = await go('CountTwistsWith1602LCD');
    t.run(200).turn(7);
    assert(t.view.lcdUsed && t.view.lcdLight);
    assert.equal(String.fromCharCode(...t.view.lcd).trim(), '7');
  },
  async DrawBitmap() {
    const t = await go('DrawBitmap');
    const lit = (page) => t.view.oled.slice(page * 128, page * 128 + 128).some((v) => v);
    t.run(200);
    assert(lit(1) && lit(6), 'one picture at the top and one at the bottom');
  },
  async DrawCircle() {
    const t = await go('DrawCircle');
    t.run(100).turn(20).run(100);
    has(t.text(), 'Radius: 20');
    assert(t.view.oled[4 * 128 + 84] & 1, 'the right edge of the circle');
  },
  async GyroAccRGB() {
    const t = await go('GyroAccRGB');
    t.run(3500);
    const angle = (axis) => +new RegExp(`ANGLE ${axis}: (-?[\\d.]+)`).exec(t.text())[1];
    near(angle('X'), 0, 2);
    t.board.set('tiltX', 40); t.board.set('tiltY', -25); t.board.set('turnZ', 90);
    t.run(2500);
    near(angle('X'), 40, 3); near(angle('Y'), -25, 3); near(angle('Z'), 90, 5);
  },
  async LaserTag() {
    const a = await go('LaserTag'), b = await go('LaserTag');
    a.friends = [b];
    a.run(2000);
    assert.equal(b.view.red, 0b11111);
    a.tap('right', 200).run(1000);
    assert.equal(b.view.red, 0b1111);
    has(b.text(2), 'Hit by 1');
    for (let i = 0; i < 4; i++) a.run(2500).tap('right', 200);
    has(b.run(100).text(2), 'GAME OVER');
  },
  async LightSensingLights() {
    const t = await go('LightSensingLights', { jp1Light: 1, light: 0 });
    assert.equal(t.run(50).view.red, 1);
    t.board.set('light', 1);
    assert.equal(t.run(50).view.red, 128);
  },
  async MemoryRGB() {
    const t = await go('MemoryRGB');
    has(t.run(500).text(2), 'Memorize!');
    const goal = [0, 1, 2, 3].map((i) => t.rgb(i).join());
    t.run(5500);
    has(t.text(2), 'Guess!');
    for (let i = 0; i < 4; i++) {
      for (let tries = 0; tries < 4 && t.run(50).rgb(i).join() !== goal[i]; tries++) t.turn(1);
      if (i < 3) t.tap('push');
    }
    has(t.run(200).text(2), 'UR Winner!');
    t.tap('left').run(100).turn(2); // the config screens: 6 lights instead of 4, and keep the rest
    for (let i = 0; i < 4; i++) t.tap('push').run(100);
    assert.deepEqual([...t.saved], [6, 4, 5, 30]);
  },
  async PlayMelody() {
    const t = await go('PlayMelody', { pot1: 0 });
    has(t.run(200).text(2), 'Push knob');
    t.tap('push');
    near(t.pitch(300), 330, 6);
    has(t.text(2), 'E');
    t.run(2100);
    near(t.pitch(300), 349, 6);
    has(t.text(2), 'F');
  },
  async RemoteControlLights() {
    const t = await go('RemoteControlLights');
    const button = (c) => { t.board.code(4, c); t.run(300); };
    t.run(300); button(8);
    has(t.text(), 'Now press'); button(9);
    has(t.text(), 'Ready!'); button(8);
    const red = t.rgb();
    assert(red[0] > 0); button(9);
    assert.notDeepEqual(t.rgb(), red); button(8);
    assert.deepEqual(t.rgb(), [0, 0, 0, 0]);
  },
  async RemoteDecoder() {
    const t = await go('RemoteDecoder');
    t.run(300); t.board.code(0x1234, 0x56); t.run(200);
    has(t.printed, 'Address: 0x1234  Command: 0x56');
  },
  async RotaryLight() {
    const t = await go('RotaryLight');
    t.run(100).turn(3);
    t.board.press('push', true);
    assert.equal(t.run(60).view.red, 8);
    t.board.press('push', false);
    assert.equal(t.run(60).view.red, 0);
  },
  async SerialMessages() {
    const a = await go('SerialMessages'), b = await go('SerialMessages');
    a.friends = [b];
    has(b.text(2) || (a.run(200), b.text(2)), 'Waiting...');
    a.tap('up').run(100);
    has(b.text(2), 'Up');
    a.tap('right').run(100);
    has(b.text(2), 'Right');
  },
  async ServoKnob() {
    const t = await go('ServoKnob', { pot1: 0.5 });
    t.run(200);
    assert(t.view.servoOn);
    near(t.view.servoAngle, 90, 2);
    t.board.set('pot1', 1);
    near(t.run(100).view.servoAngle, 180, 2);
  },
  async ShowButtonPress() {
    const t = await go('ShowButtonPress');
    has(t.run(200).text(), 'Not pressed');
    t.board.press('up', true);
    has(t.run(200).text(), '\nPressed');
  },
  async ShowButtonPressInterrupt() {
    const t = await go('ShowButtonPressInterrupt');
    t.run(100).tap('left').tap('left').tap('right').tap('down').tap('push').run(100);
    assert.deepEqual(t.text().match(/^ +(\d+)$/gm).map(Number), [2, 1, 2, 1]);
  },
  async SpeedGame() {
    const t = await go('SpeedGame');
    has(t.run(300).text(), 'Get ready...');
    while (!t.text().includes('Go!!!')) assert(t.run(20).board.time < 11000);
    t.run(200); t.board.press('up', true); t.run(200);
    near(+/time:\n(\d+)ms/.exec(t.text())[1], 210, 40);
  },
  async TemperatureToRGB() {
    const t = await go('TemperatureToRGB', { celsius: 20 });
    let [r, , b] = t.run(1500).rgb();
    assert(b > 0 && r === 0);
    t.board.set('celsius', 35);
    [r, , b] = t.run(2500).rgb();
    assert(r > 0 && b === 0);
  },
  async Thermostat() {
    const t = await go('Thermostat', { celsius: 10 });
    t.run(1500).tap('up').run(200);
    const set = number(t.view);
    has(t.text(), `Set temp: ${set}F`);
    has(t.text(), 'Current: 50.0F');
    assert.equal(t.view.irOn, 0);
    t.run(35000);
    has(t.text(), 'Heat: ON');
    assert.equal(t.view.irOn, 255);
    const again = await go('Thermostat', {}, t.saved);
    assert.equal(number(again.run(1500).view), set, 'the setting came back');
  },
  async TiltTheremin() {
    const t = await go('TiltTheremin', { pot1: 0.7 });
    t.run(3500);
    near(t.pitch(), 440, 12);
    t.board.set('tiltX', 45); t.run(1500);
    near(t.pitch(), 880, 25);
  },
  async VerifyBoard() {
    const t = await go('VerifyBoard', { paper: 1, battery: 80, jp3Mic: 1 });
    t.run(2500);
    const titles = ['RGB LEDs', '7 Segment', '7 Segment', 'Shift LEDs', 'Shift LEDs', 'Button test', 'Rotary', 'Analog Pots', 'Light sensor',
      'Temperature', 'Infrared', 'Speaker', 'Gyro/Accel.', 'Microphone', 'Servo', 'Battery'];
    for (const [i, title] of titles.entries()) {
      has(t.run(1500).text(), title);
      has(t.text(), `(${i + 1}/16)`);
      if (title === 'Infrared') near(+/Heard: +(\d+)/.exec(t.run(1500).text())[1], +/Sent: +(\d+)/.exec(t.text())[1], 1, 'codes heard');
      if (title === 'Speaker') assert(t.pitch(900) > 250);
      if (title === 'Servo') assert(t.view.servoOn);
      if (title === 'Microphone') { t.board.clap(); assert.equal(number(t.run(300).view), 1); }
      t.tap('up');
    }
    has(t.run(300).text(), 'RGB LEDs');
  },
  async WhistleColors() {
    const t = await go('WhistleColors', { jp3Mic: 1 });
    has(t.run(300).text(), 'Whistle at me!');
    t.board.set('whistle', 1500);
    near(+/(\d+) Hz/.exec(t.run(1200).text(2))[1], 1500, 15);
    assert(t.rgb().some((v) => v > 0));
  },
};

const only = process.argv.slice(2), names = only.length ? only : Object.keys(SKETCHES);
const failed = [];
for (const name of names) {
  const began = performance.now();
  try {
    assert(TESTS[name], 'this example has no test yet. Add one to test.mjs');
    await TESTS[name]();
    console.log(`ok    ${name} (${Math.round(performance.now() - began)} ms)`);
  } catch (e) {
    failed.push(name);
    console.log(`FAIL  ${name}: ${e.stack.split('\n').slice(0, 12).join('\n      ')}`);
  }
}
console.log(failed.length ? `${failed.length} of ${names.length} failed: ${failed.join(' ')}` : `All ${names.length} examples work`);
process.exitCode = failed.length ? 1 : 0;
