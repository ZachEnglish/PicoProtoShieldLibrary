// Compiles sketches with the mistakes that beginners make, and checks that each one is explained in the right
// place. Run after build.mjs with: npm test. Uses the same files as the page.

import assert from 'node:assert/strict';
import fs from 'node:fs';
import { gunzipSync } from 'node:zlib';
import { runClang } from '@yowasp/clang';
import binaryen from 'binaryen';
import { buildSketch, CompileError } from './editor/recipe.js';
import { findMistakes } from './editor/mistakes.js';

const { tree, archive } = JSON.parse(gunzipSync(fs.readFileSync(new URL('dist/compiler/board.bin', import.meta.url))));
const env = { tree, archive: new Uint8Array(Buffer.from(archive, 'base64')) };
const tools = { runClang: (args, files, options) => runClang(args, files, { ...options, fetchProgress() {} }), binaryen };
const Board = new Function(`${fs.readFileSync(new URL('page/runtime.js', import.meta.url), 'utf8')};return Board`)();

// Line 4 is top, and loop's own lines start at 10
const sketch = (loop, top = '', end = '') => `#include "PicoProtoShield.h"

PicoProtoShield g_pps;
${top}
void setup() {
  g_pps.begin();
}

void loop() {
${loop}
}
${end}`;
const plain = sketch('  delay(1);');

// What it is: [the sketch, the line, what is underlined, a part of the explanation]. No line: nothing to say.
const CASES = {
  'nothing wrong': [sketch('  blink(3);', '', 'void blink(int times) {\n  delay(times);\n}')],
  'no ;': [sketch('  int x = 5\n  delay(x);'), 10, '5', 'needs a ; at the end'],
  'no ; outside': [sketch('  delay(count);', 'int count = 0'), 4, '0', 'needs a ; at the end'],
  'no } in loop': [sketch('  if (g_pps.rotaryRead() > 3) {\n    delay(5);'), 10, '{', 'never gets its closing }'],
  'no } after setup': [plain.replace('g_pps.begin();\n}', 'g_pps.begin();'), 5, '{', 'never gets its closing }'],
  'one } too many': [sketch('  delay(1);\n  }'), 12, '}', 'no { to go with it'],
  'no )': [sketch('  if (g_pps.rotaryRead() > 3 {\n    delay(5);\n  }'), 10, '{', 'without its closing )'],
  'one ) too many': [sketch('  delay(5));'), 10, ')', 'one ) too many'],
  'no comma': [sketch('  delay(1 2);'), 10, '2', 'comma between two values'],
  'no closing quote': [sketch('  g_pps.oledPrint("hello);'), 10, '"hello);', 'Put a " after'],
  'single quotes': [sketch("  g_pps.oledPrint('hello');"), 10, "'", '"double quotes"'],
  'curly quotes': [sketch('  g_pps.oledPrint(“hello”);'), 10, '“hello”', 'curly quotes'],
  'after an umlaut': [sketch('  g_pps.oledPrint("Grüße"); delay(x);'), 10, 'x', 'Nothing is called x here'],
  'for with commas': [sketch('  for (int i = 0, i < 3, i++) {\n    delay(i);\n  }'), 10, '<', 'needs a ; between'],
  'else after ;': [sketch('  int x = 2;\n  if (x > 1);\n    delay(1);\n  else\n    delay(2);'), 13, 'else', 'has no if'],
  '=>': [sketch('  if (g_pps.rotaryRead() => 5) delay(1);'), 10, '>', 'wrong way around'],
  'one slash': [sketch('  / wait a little\n  delay(1);'), 10, '/', 'two slashes'],
  'endless comment': [sketch('  delay(1); /* hi'), 10, '/', 'never ends'],
  'misspelled on the board': [sketch('  g_pps.shift7segPrnt(5);'), 10, 'shift7segPrnt', 'Did you mean shift7segPrint?'],
  'no g_pps.': [sketch('  int x = rotaryRead();\n  delay(x);'), 10, 'rotaryRead', 'g_pps.rotaryRead'],
  'capital letters': [sketch('  Delay(100);'), 10, 'Delay', 'write delay, not Delay'],
  'capital type': [sketch('  Int x = 5;\n  delay(x);'), 10, 'Int', 'write int, not Int'],
  'capital Void': [sketch('  delay(1);', '', 'Void blink() {\n}'), 12, 'Void', 'write void, not Void'],
  'no such variable': [sketch('  delay(waitTime);'), 10, 'waitTime', 'int waitTime = 0;'],
  'no type': [sketch('  delay(count);', 'count = 0;'), 4, 'count', 'int count = 0;'],
  'twice the same name': [sketch('  int x = 1;\n  int x = 2;\n  delay(x);'), 11, 'x', 'first one is on line 10'],
  'outside of a function': [sketch('  delay(1);', 'g_pps.begin();'), 4, 'g_pps', 'outside of every function'],
  'no # in front': [plain.replace('#include', 'include'), 1, 'include', '#include'],
  'no library': [plain.replace('#include "PicoProtoShield.h"', ''), 3, 'PicoProtoShield', 'library is missing'],
  'other library': [plain.replace('\n\n', '\n#include <FastLED.h>\n'), 2, '<', "doesn't have FastLED.h"],
  'too few values': [sketch('  g_pps.rgbSetPixelColor(1);'), 10, 'rgbSetPixelColor', 'needs 2, 4 or 5 values'],
  'no value': [sketch('  delay();'), 10, 'delay', 'needs 1 value between its ( ), and this gives it none'],
  'no ( )': [sketch('  g_pps.rgbShow;'), 10, 'rgbShow', 'g_pps.rgbShow()'],
  'text in a number': [sketch('  int x = "hi";\n  delay(x);'), 10, 'x', 'This is text'],
  'nothing to store': [sketch('  int x = g_pps.rgbShow();\n  delay(x);'), 10, 'x', "doesn't give anything back"],
  'no loop': [plain.slice(0, plain.indexOf('void loop')), 7, '}', 'needs a loop() function'],
  'capital Loop': [plain.replace('void loop', 'void Loop'), 9, 'Loop', 'has to be called loop'],
  'empty': ['', 1, '', 'needs a setup() function'],
  'never written': [sketch('  blink();', 'void blink();'), 4, 'blink', 'never written'],
  'tone': [sketch('  tone(3, 440);'), 10, 'tone', 'speakerTone(440)'],
  'const': [sketch('  SIZE = 4;', 'const int SIZE = 3;'), 10, '=', 'never changes'],
  '= in an if': [sketch('  int x = 1;\n  if (x = 3) delay(x);'), 11, '=', 'Use == to compare'],
  '== to store': [sketch('  int x = 1;\n  x == 5;\n  delay(x);'), 11, '==', 'Use one = to store'],
  '; after if': [sketch('  if (g_pps.rotaryRead() > 3);\n  {\n    delay(1);\n  }'), 10, ';', 'ends the if right here'],
  'second variable': [sketch('  int count = 0;\n  count++;\n  delay(count);', 'int count = 0;'), 10, 'count', 'second count'],
  'past the end': [sketch('  int a[3] = {1, 2, 3};\n  delay(a[3]);'), 11, 'a', 'the last one is 2'],
  'too big': [sketch('  byte x = 300;\n  delay(x);'), 10, '300', "doesn't fit in a byte"],
  'between': [sketch('  int x = g_pps.rotaryRead();\n  if (1 < x < 5) delay(1);'), 11, '<', 'one pair at a time'],
  'no return': [sketch('  delay(blink());', '', 'int blink() {\n}'), 13, '}', 'without a return'],
};

let failed = 0;
async function check(name, test) {
  try { await test(); } catch (e) { failed++; console.log(`FAIL  ${name}: ${e.message}`); }
}
for (const [name, [source, line, underlined, words]] of Object.entries(CASES)) await check(name, async () => {
  const log = await buildSketch(tools, env, source).then((r) => r.log, (e) => { if (e instanceof CompileError) return e.message; throw e; });
  const [first] = findMistakes(log, source, tree['PicoProtoShield.h']);
  if (!line) return assert.equal(log, '');
  assert(first, 'no mistake was found');
  assert.deepEqual([first.line, source.slice(first.from, first.to)], [line, underlined], first.text);
  assert(first.text.includes(words), `"${first.text}" does not say "${words}"`);
});

// Sketches that compile, but that would freeze a page that isn't careful
for (const [name, [source, crash]] of Object.entries({
  'loop that never ends': [sketch('  while (true) {}')],
  'waiting before setup': [sketch('  delay(1);', 'int slow() { delay(100); return 1; }\nint x = slow();')],
  'function that calls itself': [sketch('  dig(1);', '', 'int dig(int n) {\n  volatile int hole[50];\n  hole[n % 50] = n;\n  return dig(n + 1) + hole[3];\n}'), true],
})) await check(name, async () => {
  const { wasm } = await buildSketch(tools, env, source);
  const run = async () => { const board = await Board.start(wasm, {}); for (let t = 10; t < 3000; t += 10) board.runUntil(t); };
  if (crash) await assert.rejects(run, /ran out of memory/);
  else await run();
});

console.log(failed ? `${failed} checks of mistakes failed` : `All ${Object.keys(CASES).length} kinds of mistakes are explained`);
process.exitCode = failed ? 1 : 0;
