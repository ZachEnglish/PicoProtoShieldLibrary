// Builds the page into web/dist: compiles this library and every example for the web, against the pretend
// board in core/. Run "npm ci" once, then "npm run build". Needs Node 22 or newer and git.
//
// The compiler is Clang itself, compiled for the web. It goes along with the page, for editing sketches there.

import { execFileSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { Worker, isMainThread, parentPort, workerData } from 'node:worker_threads';
import { gzipSync } from 'node:zlib';
import { runClang, runLLVM } from '@yowasp/clang';
import binaryen from 'binaryen';
import esbuild from 'esbuild';
import { buildSketch, compile } from './editor/recipe.js';

const web = path.dirname(fileURLToPath(import.meta.url)), root = path.dirname(web);
const tools = { runClang, binaryen };

// The real libraries that the board's library uses, at exact versions
const LIBRARIES = {
  'ArduinoCore-API': ['arduino/ArduinoCore-API', '0f4e57ea193a00163ae59f0f0ff478feae7eb5db'], // 1.5.2
  Adafruit_GFX: ['adafruit/Adafruit-GFX-Library', 'b64896f02d55c56e97f10842d90bf1584d2f235e'], // 2.0.1
  Adafruit_SSD1306: ['adafruit/Adafruit_SSD1306', '8e331c7a969a7e68f6e995e080ac12bf7a825f61'], // 2.5.18
  Adafruit_NeoPixel: ['adafruit/Adafruit_NeoPixel', '3a8bb927cfe1106f7c66856b18a5fbd7fedffa45'], // 1.16.0
};
const libs = path.join(web, 'libraries'), dist = path.join(web, 'dist');

const CLANG_LICENSE = `Clang, LLD and LLVM, compiled for the web by YoWASP, with libc++ and wasi-libc
https://www.npmjs.com/package/@yowasp/clang
https://github.com/llvm/llvm-project/blob/main/LICENSE.TXT
https://github.com/WebAssembly/wasi-libc/blob/main/LICENSE

The Apache License 2.0, which is printed in full under binaryen above, with these exceptions for LLVM:

As an exception, if, as a result of your compiling your Source Code, portions of this Software are embedded into an
Object form of such source code, you may redistribute such embedded portions in such Object form without complying
with the conditions of Sections 4(a), 4(b) and 4(d) of the License.

In addition, if you combine or link compiled forms of this Software with software that is licensed under the GPLv2
("Combined Software") and if a court of competent jurisdiction determines that the patent provision (Section 3), the
indemnity provision (Section 9) or other Section of the License conflicts with the conditions of the GPLv2, you may
retroactively and prospectively choose to deem waived or otherwise exclude such Section(s) of the License, but only in
their entirety and only with respect to the Combined Software.
`;

async function buildExample(env, name) {
  const source = fs.readFileSync(path.join(root, 'examples', name, `${name}.ino`), 'utf8').replace(/\r/g, '');
  const { wasm, log } = await buildSketch(tools, env, source).catch((e) => { throw new Error(`${name}\n${e.message}`); });
  if (log) console.log(`${name}\n${log}`);
  // The one line about it in the main readme, for an example whose own comment doesn't describe it
  const summary = new RegExp(`^\\| ${name} \\| (.*) \\|$`, 'm').exec(fs.readFileSync(path.join(root, 'README.md'), 'utf8'))?.[1] ?? name;
  return { source, summary, wasm: gzipSync(wasm, { level: 9 }).toString('base64') };
}

if (isMainThread) await main();
else parentPort.on('message', async (name) => parentPort.postMessage({ name, sketch: await buildExample(workerData, name) }));

async function main() {
  // "npm run page" only copies the page again, for when no sketch or library code has changed
  if (process.argv.includes('--page')) return buildPage();
  fs.rmSync(dist, { recursive: true, force: true });
  fs.mkdirSync(path.join(dist, 'compiler'), { recursive: true });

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
  for (const [name, source, flags] of parts) {
    const { object, log } = await compile(tools, tree, name, source, flags);
    if (log) console.log(log);
    objects[`${name}.o`] = object;
  }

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
  fs.writeFileSync(path.join(dist, 'sketches.js'), `const LIBRARY_VERSION = ${JSON.stringify(version)};\nconst SKETCHES = ${JSON.stringify(all)};\n`);
  pack('board', JSON.stringify({ tree, archive: Buffer.from(archive).toString('base64') }));
  const clang = path.join(web, 'node_modules/@yowasp/clang/gen');
  for (const f of fs.readdirSync(clang).filter((f) => f.endsWith('.wasm'))) pack(f, fs.readFileSync(path.join(clang, f)));
  pack('llvm-resources.tar', smallerTar(fs.readFileSync(path.join(clang, 'llvm-resources.tar'))));
  await buildPage();
  console.log(`${names.length} sketches, ${Math.round(fs.statSync(path.join(dist, 'sketches.js')).size / 1024)} KB`);
}

// Zipped here, because a web server may not do it by itself
function pack(name, data) { fs.writeFileSync(path.join(dist, 'compiler', `${name}.bin`), gzipSync(data, { level: 9 })); }

// The compiler's own headers and libraries, without the many that are for other kinds of computers
function smallerTar(tar) {
  const parts = [];
  for (let at = 0; tar[at];) {
    const name = tar.toString('utf8', at, at + 100).replace(/\0.*$/s, ''), size = parseInt(tar.toString('utf8', at + 124, at + 136), 8) || 0;
    const end = at + 512 + Math.ceil(size / 512) * 512;
    if (!/(^|\/)include\/(\w*intrin\w*\.h|altivec\.h|arm_|hexagon|hvx|opencl|riscv|lasx|lsx|(sanitizer|cuda_wrappers|hlsl|openmp_wrappers|ppc_wrappers|llvm_offload_wrappers|fuzzer|orc|profile)(\/|$))|\/__cxx03(\/|$)|^share\/.|\.so$/.test(name)) parts.push(tar.subarray(at, end));
    at = end;
  }
  return Buffer.concat([...parts, Buffer.alloc(1024)]);
}

async function buildPage() {
  fs.cpSync(path.join(web, 'page'), dist, { recursive: true });
  // The page itself is plain scripts, so everything but Compile also works straight from the disk
  const bundle = { bundle: true, minify: true, legalComments: 'none', absWorkingDir: web, logLevel: 'warning' };
  await esbuild.build({ ...bundle, entryPoints: ['editor/editor.js'], outfile: 'dist/editor.js', format: 'iife', globalName: 'Editor' });
  const { outputFiles: [worker] } = await esbuild.build({ ...bundle, entryPoints: ['editor/worker.js'], write: false, format: 'esm', target: 'es2022',
    external: ['node:*', 'fs', 'module', 'path', 'url', 'crypto'], define: { 'import.meta.url': '"https://compiler/"' } });
  pack('worker.js', worker.contents);

  // What the page has to download before it can compile. The hash is how it knows when a file has changed.
  const files = fs.readdirSync(path.join(dist, 'compiler')).sort().map((f) => {
    const data = fs.readFileSync(path.join(dist, 'compiler', f));
    return { name: f.replace(/\.bin$/, ''), size: data.length, hash: createHash('sha256').update(data).digest('hex').slice(0, 12) };
  });
  const runtime = fs.readFileSync(path.join(web, 'page/runtime.js'), 'utf8');
  fs.writeFileSync(path.join(dist, 'runtime.js'), `// Built from web/page/runtime.js. As text, because the page starts it as a worker.
const RUNTIME = ${JSON.stringify(runtime)};\nconst COMPILER_FILES = ${JSON.stringify(files)};\n`);

  // Parts of all of these go along with the page, so their licenses do too
  const licenses = { 'ArduinoCore-API': 'LICENSE', Adafruit_GFX: 'LICENSE', Adafruit_SSD1306: 'LICENSE', Adafruit_NeoPixel: 'COPYING' };
  const modules = path.join(web, 'node_modules');
  const used = [...fs.readdirSync(path.join(modules, '@codemirror')).map((n) => `@codemirror/${n}`), ...fs.readdirSync(path.join(modules, '@lezer')).map((n) => `@lezer/${n}`),
    'codemirror', 'crelt', 'style-mod', 'w3c-keyname', '@marijn/find-cluster-break', 'binaryen'];
  const text = (dir) => fs.readFileSync(path.join(dir, fs.readdirSync(dir).find((f) => /^(LICENSE|COPYING)/.test(f))), 'utf8');
  fs.writeFileSync(path.join(dist, 'licenses.txt'), [`PicoProtoShield library and simulator\n\n${fs.readFileSync(path.join(root, 'LICENSE'), 'utf8')}`,
    ...Object.entries(licenses).map(([name, file]) => `${name}\nhttps://github.com/${LIBRARIES[name][0]} at ${LIBRARIES[name][1]}\n\n${fs.readFileSync(path.join(libs, name, file), 'utf8')}`),
    ...used.map((name) => `${name}\nhttps://www.npmjs.com/package/${name}\n\n${text(path.join(modules, name))}`),
    CLANG_LICENSE,
  ].join(`\n\n${'='.repeat(80)}\n\n`));
}
