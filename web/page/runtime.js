// Runs one sketch on one pretend board (core/board.cpp). The page starts this in a Web Worker for each
// board, so a busy sketch never freezes the page. test.mjs uses the Board class directly.
'use strict';

// What core/board.cpp calls its inputs and its View, in the same order
const INPUTS = ['pot1', 'pot2', 'pot3', 'light', 'celsius', 'tiltX', 'tiltY', 'turnZ', 'battery', 'whistle', 'jp1Light', 'jp3Mic', 'paper'];
const BUTTONS = ['up', 'down', 'left', 'right', 'push'];
const VIEW = [['red', 1], ['left', 1], ['right', 1], ['rgb', 32], ['oledOn', 1], ['oledInvert', 1], ['oledContrast', 1],
  ['lcdUsed', 1], ['lcdLight', 1], ['servoOn', 1], ['servoAngle', 1], ['irOn', 1], ['picoLed', 1], ['lcd', 32], ['oled', 1024]];

class Board {
  // on: what to do when the sketch sends something out. { ir(address, command), serial(port, letter, baud), saved(bytes) }
  static async start(wasm, on, { saved, inputs, seed } = {}) {
    const board = new Board();
    const env = {
      sim_yield: () => board.pause(),
      sim_full: () => { throw new Error('The sketch ran out of memory. Does a function keep calling itself?'); },
      sim_ir: on.ir ?? (() => {}),
      sim_serial: on.serial ?? (() => {}),
      sim_saved: (at, count) => on.saved?.(new Uint8Array(board.x.memory.buffer).slice(at, at + count)),
    };
    // The C library asks for these. Sketches have no files and no command line.
    const wasi = new Proxy({}, { get: (_, name) => name === 'proc_exit' ? () => { throw new Error('The sketch stopped itself'); } : () => 0 });
    const { instance } = await WebAssembly.instantiate(wasm, { env, wasi_snapshot_preview1: wasi });
    const x = board.x = instance.exports;
    x._initialize();
    board.room = x.sim_paused();
    x.sim_seed(seed ?? Math.floor(Math.random() * 2 ** 31));
    if (saved) board.bytes(x.sim_eeprom(), saved.length).set(saved);
    for (const name in inputs) board.set(name, inputs[name]);
    return board;
  }

  bytes(at, count) { return new Uint8Array(this.x.memory.buffer, at, count); }
  get time() { return this.x.sim_time(); } // milliseconds since the board was switched on

  // Pausing: Asyncify packs the sketch's stack away and returns all the way out of sim_main. Calling sim_main
  // again puts it back, and the sketch carries on as if nothing happened.
  pause() {
    if (this.x.asyncify_get_state() === 2) this.x.asyncify_stop_rewind();
    else this.x.asyncify_start_unwind(this.room);
  }
  runUntil(ms) {
    this.x.sim_until(ms);
    if (this.started) this.x.asyncify_start_rewind(this.room);
    this.started = true;
    this.x.sim_main();
    this.x.asyncify_stop_unwind();
  }

  set(name, value) { this.x.sim_set(INPUTS.indexOf(name), Number(value)); }
  press(button, down) { this.x.sim_press(BUTTONS.indexOf(button), down ? 1 : 0); }
  turn(clicks) { this.x.sim_turn(clicks); }
  clap() { this.x.sim_clap(); }
  code(address, command) { this.x.sim_code(address, command); }
  letter(port, letter, baud = 0) { this.x.sim_letter(port, letter, baud); }

  view() {
    let at = this.x.sim_view();
    const view = {};
    for (const [name, size] of VIEW) {
      view[name] = size === 1 ? this.bytes(at, 1)[0] : this.bytes(at, size).slice();
      at += size;
    }
    return view;
  }
  sound() {
    const count = this.x.sim_sound_take();
    return new Int16Array(this.x.memory.buffer, this.x.sim_sound(), count).slice();
  }
}

// ------------------------------------------------------------ In a worker

function runWorker() {
  const SLICE = 4; // milliseconds of board time between looks at the clock
  let board, startedAt = 0, offset = 0, last = '', early = [];

  function crash(e) {
    board = null;
    postMessage({ type: 'crashed', message: e instanceof WebAssembly.RuntimeError ? 'The sketch crashed: ' + e.message : e.message });
  }
  function tick() {
    if (!board) return;
    const began = performance.now();
    try {
      let target = began - startedAt - offset;
      while (board.time < target && performance.now() - began < 14) board.runUntil(Math.min(board.time + SLICE, target));
      // Too slow to keep up, or the browser put the page to sleep: let the board's clock run late
      if (target - board.time > 60) offset += target - board.time;
      const sound = board.sound();
      if (sound.length) postMessage({ type: 'sound', sound, rate: board.x.sim_sound_rate() }, [sound.buffer]);
      const view = board.view(), key = Object.values(view).join();
      if (key !== last) postMessage({ type: 'view', view });
      last = key;
    } catch (e) { return crash(e); }
    setTimeout(tick, 8);
  }

  self.onmessage = async ({ data: m }) => {
    if (m.type === 'start') {
      try {
        const stream = new Blob([m.wasm]).stream().pipeThrough(new DecompressionStream('gzip'));
        const bytes = await new Response(stream).arrayBuffer();
        board = await Board.start(bytes, {
          ir: (address, command) => postMessage({ type: 'ir', address, command }),
          serial: (port, letter, baud) => postMessage({ type: 'serial', port, letter, baud }),
          saved: (bytes) => postMessage({ type: 'saved', bytes }),
        }, m);
        for (const [name, args] of early) board[name](...args);
        startedAt = performance.now();
        tick();
      } catch (e) { crash(e); }
    } else if (board) {
      board[m.type](...m.args);
    } else {
      early.push([m.type, m.args]);
    }
  };
}
if (typeof WorkerGlobalScope !== 'undefined' && self instanceof WorkerGlobalScope) runWorker();
