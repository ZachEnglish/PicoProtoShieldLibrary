// How a sketch becomes something the page can run. build.mjs uses this for the examples, and the page uses
// it for a sketch that someone is editing, so both always work the same way.

import { sketchToCpp } from './sketch.js';

const TARGET = ['--target=wasm32-wasip1', '-Os', '-Iinclude'];
const CPP = ['-std=gnu++17', '-fno-exceptions', '-fno-rtti', '-Wno-main',
  '-DARDUINO=10819', '-DARDUINO_ARCH_RP2040', '-DARDUINO_RASPBERRY_PI_PICO_2', '-DPICO_RP2350'];
const SKETCH = [
  // Calls board.cpp at every step, so that a sketch can always be paused, even inside while (true) {}
  '-fsanitize-coverage=trace-pc,no-prune', '-fno-finite-loops',
  '-Wall', '-Wextra', '-Wshadow', '-Wno-unused', '-Wno-unused-parameter', '-Wno-sign-compare', '-Wno-missing-field-initializers',
  '-Wunused-value', '-Wunused-comparison', '-Wempty-body',
  '-ferror-limit=20', '-fno-caret-diagnostics',
];

export class CompileError extends Error {}

// Runs one tool. Gives back the files it made and what it printed.
async function run(tool, args, files) {
  let log = '';
  const text = new TextDecoder();
  try {
    const made = await tool(args, files, { stderr: (b) => { if (b) log += text.decode(b, { stream: true }); }, decodeASCII: false });
    return { made, log };
  } catch (e) {
    if (e.name === 'Exit' || 'code' in e) throw new CompileError(log || String(e));
    throw e;
  }
}

// tree: every header, as folders inside of folders
export async function compile({ runClang }, tree, name, source, flags = []) {
  const out = `${name}.o`, cpp = !name.endsWith('.c');
  const { made, log } = await run(runClang, [cpp ? 'clang++' : 'clang', ...TARGET, ...(cpp ? CPP : []), ...flags, '-c', name, '-o', out], { [name]: source, include: tree });
  return { object: made[out], log };
}

async function link({ runClang, binaryen }, object, archive) {
  const { made } = await run(runClang, ['clang++', '--target=wasm32-wasip1', '-mexec-model=reactor', '-Os', '-s',
    '-Wl,--gc-sections', '-Wl,-u,sim_main', 'sketch.o', 'board.a', '-o', 'sketch.wasm'], { 'sketch.o': object, 'board.a': archive });
  // Asyncify is what lets a sketch pause in the middle of anything, even delay() deep inside a library
  const module = binaryen.readBinary(made['sketch.wasm']);
  const has = binaryen.Features;
  module.setFeatures(has.MutableGlobals | has.SignExt | has.NontrappingFPToInt | has.BulkMemory | has.BulkMemoryOpt |
    has.CallIndirectOverlong | has.ReferenceTypes | has.Multivalue);
  binaryen.setOptimizeLevel(2);
  binaryen.setShrinkLevel(1);
  binaryen.setPassArgument('asyncify-imports', 'env.sim_yield');
  module.runPasses(['asyncify']);
  module.optimize();
  const wasm = module.emitBinary();
  module.dispose();
  return wasm;
}

// Gives back { wasm, log }. Throws a CompileError, with what the compiler said, when the sketch has a mistake.
// mistakes.js reads what it said.
export async function buildSketch(tools, { tree, archive }, source) {
  const { cpp, lines } = sketchToCpp(source.replace(/\r/g, ''));
  const inSketch = (log) => log.replace(/^sketch\.cpp:(\d+)/gm, (_, n) => (lines[n] ? `sketch.ino:${lines[n]}` : 'added'));
  try {
    const { object, log } = await compile(tools, tree, 'sketch.cpp', cpp, SKETCH);
    return { wasm: await link(tools, object, archive), log: inSketch(log) };
  } catch (e) {
    if (e instanceof CompileError) e.message = inSketch(e.message);
    throw e;
  }
}
