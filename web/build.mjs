// Builds the page into web/dist: compiles this library and every example for the web, against the pretend
// board in core/. Run "npm ci" once, then "npm run build". Needs Node 22 or newer and git.
//
// The compiler is Clang itself, compiled for the web. It also runs in a browser, so the same steps can
// one day compile a sketch that someone is editing on the page.

import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { createRequire } from 'node:module';
import { fileURLToPath } from 'node:url';
import { Worker, isMainThread, parentPort, workerData } from 'node:worker_threads';
import { gzipSync } from 'node:zlib';
import { runClang, runLLVM } from '@yowasp/clang';
import binaryen from 'binaryen';

const web = path.dirname(fileURLToPath(import.meta.url)), root = path.dirname(web);
const { sketchToCpp } = createRequire(import.meta.url)('./sketch.cjs');

// The real libraries that the board's library uses, at exact versions
const LIBRARIES = {
  'ArduinoCore-API': ['arduino/ArduinoCore-API', '0f4e57ea193a00163ae59f0f0ff478feae7eb5db'], // 1.5.2
  Adafruit_GFX: ['adafruit/Adafruit-GFX-Library', 'b64896f02d55c56e97f10842d90bf1584d2f235e'], // 2.0.1
  Adafruit_SSD1306: ['adafruit/Adafruit_SSD1306', '8e331c7a969a7e68f6e995e080ac12bf7a825f61'], // 2.5.18
  Adafruit_NeoPixel: ['adafruit/Adafruit_NeoPixel', '3a8bb927cfe1106f7c66856b18a5fbd7fedffa45'], // 1.16.0
};
const libs = path.join(web, 'libraries');

// ------------------------------------------------------------ Compiling

const TARGET = ['--target=wasm32-wasip1', '-Os', '-Iinclude'];
const CPP = ['-std=gnu++17', '-fno-exceptions', '-fno-rtti', '-Wno-main',
  '-DARDUINO=10819', '-DARDUINO_ARCH_RP2040', '-DARDUINO_RASPBERRY_PI_PICO_2', '-DPICO_RP2350'];

async function compile(tree, name, source, flags = []) {
  const out = `${name}.o`, cpp = !name.endsWith('.c');
  let log = '';
  try {
    const files = await runClang([cpp ? 'clang++' : 'clang', ...TARGET, ...(cpp ? CPP : []), ...flags, '-c', name, '-o', out],
      { [name]: source, include: tree }, { stderr: (b) => { if (b) log += new TextDecoder().decode(b); }, decodeASCII: false });
    if (log) console.log(log);
    return files[out];
  } catch (e) {
    throw new Error(`${name} did not compile\n${log || e}`);
  }
}
async function link(object, archive) {
  const { 'sketch.wasm': wasm } = await runClang(['clang++', '--target=wasm32-wasip1', '-mexec-model=reactor', '-Os', '-s',
    '-Wl,--gc-sections', 'sketch.o', 'board.a', '-o', 'sketch.wasm'], { 'sketch.o': object, 'board.a': archive });
  // Asyncify is what lets a sketch pause in the middle of anything, even delay() deep inside a library
  const module = binaryen.readBinary(wasm);
  const has = binaryen.Features;
  module.setFeatures(has.MutableGlobals | has.SignExt | has.NontrappingFPToInt | has.BulkMemory | has.BulkMemoryOpt |
    has.CallIndirectOverlong | has.ReferenceTypes | has.Multivalue);
  binaryen.setOptimizeLevel(2);
  binaryen.setShrinkLevel(1);
  binaryen.setPassArgument('asyncify-imports', 'env.sim_yield');
  module.runPasses(['asyncify']);
  module.optimize();
  const done = module.emitBinary();
  module.dispose();
  return done;
}

async function buildSketch({ tree, archive }, name) {
  const source = fs.readFileSync(path.join(root, 'examples', name, `${name}.ino`), 'utf8').replace(/\r/g, '');
  // trace-pc calls board.cpp at every step, so a sketch can always be paused
  const object = await compile(tree, `${name}.cpp`, sketchToCpp(source, `${name}.ino`), ['-fsanitize-coverage=trace-pc']);
  const wasm = await link(object, archive);
  // The one line about it in the main readme, for an example whose own comment doesn't describe it
  const summary = new RegExp(`^\\| ${name} \\| (.*) \\|$`, 'm').exec(fs.readFileSync(path.join(root, 'README.md'), 'utf8'))?.[1] ?? name;
  return { source, summary, wasm: gzipSync(wasm, { level: 9 }).toString('base64') };
}

if (isMainThread) await main();
else parentPort.on('message', async (name) => parentPort.postMessage({ name, sketch: await buildSketch(workerData, name) }));

async function main() {
  // "npm run page" only copies the page again, for when no sketch or library code has changed
  if (process.argv.includes('--page')) return buildPage(fs.readFileSync(path.join(web, 'dist/sketches.js')));

  for (const [name, [repo, commit]] of Object.entries(LIBRARIES)) {
    const dir = path.join(libs, name), git = (...args) => execFileSync('git', ['-C', dir, ...args], { stdio: ['ignore', 'pipe', 'inherit'] }).toString().trim();
    if (fs.existsSync(path.join(dir, '.git')) && git('log', '-1', '--format=%H') === commit) continue;
    fs.rmSync(dir, { recursive: true, force: true });
    fs.mkdirSync(dir, { recursive: true });
    git('init', '-q');
    git('fetch', '-q', '--depth', '1', `https://github.com/${repo}`, commit);
    git('checkout', '-q', 'FETCH_HEAD');
  }

  // Every header goes into one folder, the way #include <...> expects to find them
  const headers = {};
  function addHeaders(dir, to = '', inside = false) {
    for (const f of fs.readdirSync(dir, { withFileTypes: true })) {
      if (f.isDirectory()) { if (inside) addHeaders(path.join(dir, f.name), `${to}${f.name}/`, true); }
      else if (/\.(h|hpp|impl)$|^glcdfont\.c$/.test(f.name)) headers[to + f.name] ??= fs.readFileSync(path.join(dir, f.name), 'utf8');
    }
  }
  addHeaders(path.join(web, 'core'), '', true);
  addHeaders(path.join(root, 'src'));
  addHeaders(path.join(libs, 'ArduinoCore-API/api'), 'api/', true);
  for (const f of ['pgmspace.h', 'dtostrf.h']) headers[`avr/${f}`] = headers[`api/deprecated-avr-comp/avr/${f}`];
  addHeaders(path.join(libs, 'Adafruit_GFX/src'));
  addHeaders(path.join(libs, 'Adafruit_SSD1306'));
  addHeaders(path.join(libs, 'Adafruit_NeoPixel'));

  // The compiler wants folders inside of folders, not paths
  const tree = {};
  for (const [name, text] of Object.entries(headers)) {
    const parts = name.split('/'), file = parts.pop();
    parts.reduce((at, dir) => (at[dir] ??= {}), tree)[file] = text;
  }

  const read = (...p) => fs.readFileSync(path.join(...p), 'utf8');
  const quiet = ['-w']; // other people's code
  const objects = {};
  const parts = [
    ['board.cpp', read(web, 'core/board.cpp'), ['-Wall', '-D__arm__']],
    ...fs.readdirSync(path.join(root, 'src')).filter((f) => f.endsWith('.cpp')).map((f) => [f, read(root, 'src', f), []]),
    ...['String', 'Print', 'Stream', 'Common'].map((f) => [`api_${f}.cpp`, `#include <Arduino.h>\n${read(libs, 'ArduinoCore-API/api', f + '.cpp').replace(/#include "(\w+\.h|deprecated)/g, '#include "api/$1')}`, quiet]),
    ['dtostrf.c', '#include "api/deprecated-avr-comp/avr/dtostrf.c.impl"\n', quiet],
    ['Adafruit_GFX.cpp', read(libs, 'Adafruit_GFX/src/Adafruit_GFX.cpp'), quiet],
    ['Adafruit_SSD1306.cpp', read(libs, 'Adafruit_SSD1306/Adafruit_SSD1306.cpp'), [...quiet, '-D__ARM_ARCH=8']],
    // This one picks its code by chip. board.cpp has the few functions that need the chip.
    ['Adafruit_NeoPixel.cpp', read(libs, 'Adafruit_NeoPixel/Adafruit_NeoPixel.cpp'), [...quiet, '-D__arm__']],
  ];
  for (const [name, source, flags] of parts) objects[`${name}.o`] = await compile(tree, name, source, flags);

  const { 'board.a': archive } = await runLLVM(['ar', 'rcs', 'board.a', ...Object.keys(objects)], objects);

  // Several sketches at once, one on each processor core
  const sketches = {}, names = fs.readdirSync(path.join(root, 'examples')).sort(), todo = [...names];
  await Promise.all(Array.from({ length: Math.min(os.availableParallelism(), 8) }, () => new Promise((done, fail) => {
    const worker = new Worker(fileURLToPath(import.meta.url), { workerData: { tree, archive } });
    const next = () => (todo.length ? worker.postMessage(todo.shift()) : worker.terminate().then(done));
    worker.on('error', fail);
    worker.on('message', ({ name, sketch }) => { sketches[name] = sketch; next(); });
    next();
  })));

  const version = /^version=(.*)$/m.exec(read(root, 'library.properties'))[1];
  const all = Object.fromEntries(names.map((name) => [name, sketches[name]]));
  buildPage(`const LIBRARY_VERSION = ${JSON.stringify(version)};\nconst SKETCHES = ${JSON.stringify(all)};\n`);
  console.log(`${names.length} sketches, ${Math.round(fs.statSync(path.join(web, 'dist/sketches.js')).size / 1024)} KB`);
}

// Everything is in plain scripts, so the page also works straight from the disk
function buildPage(sketches) {
  const dist = path.join(web, 'dist');
  fs.rmSync(dist, { recursive: true, force: true });
  fs.cpSync(path.join(web, 'page'), dist, { recursive: true });
  fs.writeFileSync(path.join(dist, 'sketches.js'), sketches);
  // Parts of these libraries are inside the compiled sketches, so their licenses go along
  const licenses = { 'ArduinoCore-API': 'LICENSE', Adafruit_GFX: 'LICENSE', Adafruit_SSD1306: 'LICENSE', Adafruit_NeoPixel: 'COPYING' };
  fs.writeFileSync(path.join(dist, 'licenses.txt'), [`PicoProtoShield library and simulator\n\n${fs.readFileSync(path.join(root, 'LICENSE'), 'utf8')}`,
    ...Object.entries(licenses).map(([name, file]) => `${name}\nhttps://github.com/${LIBRARIES[name][0]} at ${LIBRARIES[name][1]}\n\n${fs.readFileSync(path.join(libs, name, file), 'utf8')}`),
  ].join(`\n\n${'='.repeat(80)}\n\n`));
  const runtime = fs.readFileSync(path.join(web, 'page/runtime.js'), 'utf8');
  fs.writeFileSync(path.join(dist, 'runtime.js'), `// Built from web/page/runtime.js. As text, because the page starts it as a worker.\nconst RUNTIME = ${JSON.stringify(runtime)};\n`);
}
