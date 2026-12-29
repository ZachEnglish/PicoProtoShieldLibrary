// Draws the board, passes what people do to it on to the sketch, and plays the speaker. The sketch itself
// runs in a worker (runtime.js).
'use strict';

const $ = (id) => document.getElementById(id);
const escape = (s) => s.replace(/[&<>"']/g, (c) => `&#${c.charCodeAt(0)};`);

// A browser may refuse storage, for example in a private window. Everything still works.
const store = {
  get(key) { try { return JSON.parse(localStorage.getItem('pps:' + key)); } catch { return null; } },
  set(key, value) { try { localStorage.setItem('pps:' + key, JSON.stringify(value)); } catch { /* not kept */ } },
};

// ------------------------------------------------------------ What a sketch uses, found by reading it

const USES = {
  up: /buttonUp|UpButton/, down: /buttonDown|DownButton/, left: /buttonLeft|LeftButton/, right: /buttonRight|RightButton/,
  push: /buttonRotary|RotaryEncoderButton/, turn: /rotaryRead/,
  pot1: /pot1Read/, pot2: /pot2Read/, pot3: /pot3Read/, light: /lightMeterRead/, mic: /micUpdate/, celsius: /takeTemperatureReading/,
  tilt: /mpuUpdate/, battery: /battery[A-Z]/, remote: /irReceived/, paper: /irSend\([^)]*true/, relay: /relay/i,
  oled: /oled[A-Z]/, serial: /\bSerial\./, two: /\bSerial1\.|irSend\((?![^)]*true)/,
};

// What can be changed, and where it starts
const START = { pot1: 0.5, pot2: 0.5, pot3: 0.5, light: 0.5, celsius: 21, tiltX: 0, tiltY: 0, turnZ: 0, battery: 80, whistle: 0, jp1Light: 0, jp3Mic: 0, paper: 0 };
const inputs = { ...START };
let boards = [], uses = {}, current = '';

function set(name, value) {
  inputs[name] = value;
  boards.forEach((b) => b.send('set', name, value));
  boards.forEach((b) => b.place());
  document.querySelectorAll(`[data-input="${name}"]`).forEach((el) => {
    if (el.type === 'checkbox') el.checked = !!value;
    else el.value = value;
    const out = el.parentElement.querySelector('output');
    if (out) out.textContent = SLIDERS[name].say(value);
  });
  if (name.startsWith('tilt')) placePad();
}

const percent = (v) => `${Math.round(v * 100)}%`;
const volts = (v) => `${(v * 3.3).toFixed(2)} V`;
const SLIDERS = {
  pot1: { name: 'Pot 1', from: 0, to: 1, step: 0.005, say: volts },
  pot2: { name: 'Pot 2', from: 0, to: 1, step: 0.005, say: volts },
  pot3: { name: 'Pot 3', from: 0, to: 1, step: 0.005, say: volts },
  light: { name: 'Light', from: 0, to: 1, step: 0.01, say: percent },
  celsius: { name: 'Warmth', from: 0, to: 45, step: 0.5, say: (v) => `${Math.round(v * 1.8 + 32)} °F` },
  battery: { name: 'Charge', from: 0, to: 100, step: 1, say: (v) => (v < 0 ? 'none' : `${v}%`) },
  turnZ: { name: 'Spin', from: -180, to: 180, step: 1, say: (v) => `${v}°` },
};

// ------------------------------------------------------------ Sound

const speaker = {
  on: store.get('sound') !== false, ctx: null, next: [],
  // Browsers only allow sound after a press
  unlock() {
    const Audio = window.AudioContext || window.webkitAudioContext;
    if (!this.ctx && Audio) {
      this.ctx = new Audio();
      this.out = this.ctx.createGain();
      this.out.gain.value = this.on ? 0.8 : 0;
      this.out.connect(this.ctx.destination);
    }
    if (this.ctx?.state === 'suspended') this.ctx.resume();
  },
  play(n, samples, rate) {
    if (!this.ctx || this.ctx.state !== 'running') return;
    const buffer = this.ctx.createBuffer(1, samples.length, rate), data = buffer.getChannelData(0);
    for (let i = 0; i < samples.length; i++) data[i] = samples[i] / 32768;
    const source = this.ctx.createBufferSource(), now = this.ctx.currentTime;
    source.buffer = buffer;
    source.connect(this.out);
    // Each piece starts exactly where the last one ends. A small head start hides small delays.
    if (!(this.next[n] > now) || this.next[n] > now + 0.3) this.next[n] = now + 0.05;
    source.start(this.next[n]);
    this.next[n] += buffer.duration;
  },
  toggle() {
    this.on = !this.on;
    store.set('sound', this.on);
    if (this.out) this.out.gain.value = this.on ? 0.8 : 0;
    this.show();
  },
  show() {
    $('sound').textContent = this.on ? 'Sound on' : 'Sound off';
    $('sound').setAttribute('aria-pressed', this.on);
  },
};

// ------------------------------------------------------------ The drawing, in millimeters as in the board's KiCad file

const LED_X = Array.from({ length: 8 }, (_, i) => 54.1 + 7.87 * i);
const BUTTON_AT = { up: [137.6, 130], down: [137.6, 146], left: [129.6, 138], right: [145.6, 138] };
const ENCODER = [117.1, 142.5];
const POT_AT = { pot1: [97.25, 145.9], pot2: [104.45, 145.9], pot3: [100.85, 136.5] };
const CLICKS_PER_TURN = 20;

function digitSvg(x, y, side) {
  const w = 6.6, h = 6.4, t = 1.25; // one half of the digit
  const across = (n, yy) => `<path data-seg="${side}${n}" d="M${0.75} ${yy}l.6-.62h${w - 2.7}l.6.62-.6.62h-${w - 2.7}z"/>`;
  const upright = (n, xx, yy) => `<path data-seg="${side}${n}" d="M${xx} ${yy + 0.75}l.62.6v${h - 2.7}l-.62.6-.62-.6v-${h - 2.7}z"/>`;
  return `<g transform="translate(${x} ${y}) skewX(-6)" class="digit">${across(0, 0)}${upright(1, w, 0)}${upright(2, w, h)}${across(3, 2 * h)}${upright(4, 0, h)}${upright(5, 0, 0)}${across(6, h)}
    <circle data-seg="${side}7" cx="${w + 1.9}" cy="${2 * h}" r="${t / 1.8}"/></g>`;
}

function boardSvg(n) {
  const part = (kind, name, label, inside) => `<g class="part ${kind}" data-part="${name}" tabindex="0" role="button" aria-label="${label}">${inside}</g>`;
  return `<svg viewBox="45 40 106 112" role="group" aria-label="${n ? 'Second board' : 'Board'}">
    <defs>
      <filter id="blur${n}" x="-100%" y="-100%" width="300%" height="300%"><feGaussianBlur stdDeviation="1.1"/></filter>
    </defs>
    ${LED_X.map((x) => `<circle cx="${x}" cy="53.3" r="1.65" fill="#e9e4cf"/>`).join('')}
    ${LED_X.map((x, i) => `<g data-rgb="${i}" opacity="0"><circle cx="${x}" cy="53.3" r="4" filter="url(#blur${n})"/><circle cx="${x}" cy="53.3" r="1.7"/><circle cx="${x}" cy="53.3" r=".8" fill="#fff" opacity=".7"/></g>`).join('')}
    ${LED_X.map((x, i) => `<g data-red="${i}" opacity="0"><circle cx="${x}" cy="60.3" r="2" fill="#ff2a1a" filter="url(#blur${n})"/><rect x="${x - 0.8}" y="59.6" width="1.6" height="1.4" rx=".3" fill="#ff7a66"/></g>`).join('')}
    <g data-ir opacity="0"><ellipse cx="116" cy="45" rx="3" ry="4.5" fill="#c86bff" filter="url(#blur${n})"/></g>
    <circle data-pico cx="77.5" cy="144.8" r="1.4" fill="#5dff6a" opacity="0" filter="url(#blur${n})"/>
    <circle data-speaker cx="107.6" cy="80.7" r="11" fill="none" stroke="#fff" stroke-width=".8" opacity="0"/>
    <rect x="124.6" y="91.8" width="24.9" height="18.4" rx=".4" fill="#26282a"/>
    <g class="digits">${digitSvg(128, 94.6, 'L')}${digitSvg(140.4, 94.6, 'R')}</g>
    <g><rect x="121.6" y="59" width="27.4" height="26.4" rx="1" fill="#14365f"/>
      <g fill="#d6c36a">${[131.5, 134.05, 136.6, 139.15].map((x) => `<circle cx="${x}" cy="60.8" r=".75"/>`).join('')}</g>
      <rect x="122" y="63.6" width="26.6" height="17.6" rx=".4" fill="#0a0d10"/></g>
    ${Object.entries(POT_AT).map(([name, [x, y]]) => part('turn', name, `${SLIDERS[name].name}, turn it with the arrow keys`, `
      <circle class="hit" cx="${x}" cy="${y}" r="3.4"/><g data-dial="${name}"><circle cx="${x}" cy="${y}" r="2.7" fill="#f4f4ee"/><path d="M${x} ${y - 2.3}v2.3" stroke="#222" stroke-width=".75" stroke-linecap="round"/></g>
      <circle class="ring" cx="${x}" cy="${y}" r="3.25"/>`)).join('')}
    ${part('turn', 'turn', 'Rotary knob, turn it with the arrow keys', `<circle class="hit" cx="${ENCODER[0]}" cy="${ENCODER[1]}" r="8.2"/>
      <g data-knob><circle cx="${ENCODER[0]}" cy="${ENCODER[1]}" r="7" fill="#24272a" stroke="#111" stroke-width=".4"/>
      ${Array.from({ length: 24 }, (_, i) => `<path d="M${ENCODER[0]} ${ENCODER[1] - 6.8}v1" stroke="#4b5157" stroke-width=".5" transform="rotate(${i * 15} ${ENCODER})"/>`).join('')}
      <path d="M${ENCODER[0]} ${ENCODER[1] - 6.3}v1.7" stroke="#fff" stroke-width=".9" stroke-linecap="round"/></g><circle class="ring" cx="${ENCODER[0]}" cy="${ENCODER[1]}" r="7.7"/>`)}
    ${part('button', 'push', 'Press the rotary knob', `<circle class="cap" cx="${ENCODER[0]}" cy="${ENCODER[1]}" r="3.8"/><circle class="ring" cx="${ENCODER[0]}" cy="${ENCODER[1]}" r="3.8"/>`)}
    ${Object.entries(BUTTON_AT).map(([name, [x, y]]) => part('button', name, `${name} button`, `<rect class="hit" x="${x - 4}" y="${y - 4}" width="8" height="8"/><circle class="cap" cx="${x}" cy="${y}" r="2"/><circle class="ring" cx="${x}" cy="${y}" r="3.4"/>`)).join('')}
    ${part('jumper', 'jp1Light', 'Jumper JP1: pot 3 or light sensor', '<rect class="hit" x="67.6" y="88.8" width="8.9" height="5.2"/><rect data-cap="jp1Light" y="90" width="5" height="2.8" rx=".5" fill="#2f7fe0" stroke="#0d3f7c" stroke-width=".3"/><rect class="ring" x="67.8" y="89.3" width="8.6" height="4.2" rx=".8"/>')}
    ${part('jumper', 'jp3Mic', 'Jumper JP3: pot 2 or microphone', '<rect class="hit" x="103.9" y="130.4" width="4.8" height="9.4"/><rect data-cap="jp3Mic" x="104.9" width="2.8" height="5" rx=".5" fill="#2f7fe0" stroke="#0d3f7c" stroke-width=".3"/><rect class="ring" x="104.2" y="131" width="4.2" height="8.6" rx=".8"/>')}
  </svg>`;
}

// Half power looks brighter than half to our eyes, so stretch the dark end
const glow = (v) => Math.min(1, v / 255) ** 0.45;
function lamp([r, g, b, w]) {
  const color = [r + w, g + w * 0.92, b + w * 0.8], top = Math.max(...color);
  if (!top) return null;
  return { fill: `rgb(${color.map((c) => Math.round(255 * (c / top) ** 0.6))})`, opacity: 0.35 + 0.65 * glow(top) };
}

function drawScreen(canvas, view) {
  const g = canvas.getContext('2d'), image = g.createImageData(128, 64), pixels = new Uint32Array(image.data.buffer);
  for (let y = 0; y < 64; y++)
    for (let x = 0; x < 128; x++) {
      const lit = view.oledOn && (view.oled[(y >> 3) * 128 + x] >> (y & 7) & 1) !== view.oledInvert;
      pixels[y * 128 + x] = lit ? 0xfffff3dc : 0xff0c0805;
    }
  g.putImageData(image, 0, 0);
}

// ------------------------------------------------------------ A board

class BoardView {
  constructor(n) {
    this.n = n;
    this.el = document.createElement('figure');
    this.el.className = 'board';
    this.el.innerHTML = `<img src="board.webp" alt="">${boardSvg(n)}<canvas width="128" height="64"></canvas>`;
    const q = (s) => this.el.querySelector(s), all = (s) => [...this.el.querySelectorAll(s)];
    Object.assign(this, {
      rgb: all('[data-rgb]'), red: all('[data-red]'), segments: all('[data-seg]'), canvas: q('canvas'),
      ir: q('[data-ir]'), pico: q('[data-pico]'), ripple: q('[data-speaker]'), knob: q('[data-knob]'), knobAngle: 0,
    });
    all('.button').forEach((el) => this.wireButton(el));
    all('.jumper').forEach((el) => {
      const flip = () => set(el.dataset.part, inputs[el.dataset.part] ? 0 : 1);
      el.addEventListener('click', flip);
      el.addEventListener('keydown', (e) => { if (e.key === ' ' || e.key === 'Enter') e.preventDefault(), flip(); });
    });
    all('.turn').forEach((el) => this.wireTurn(el));
    this.el.addEventListener('contextmenu', (e) => e.preventDefault());
    this.place();
  }

  start(sketch) {
    this.stop();
    const url = URL.createObjectURL(new Blob([RUNTIME], { type: 'text/javascript' }));
    this.worker = new Worker(url);
    URL.revokeObjectURL(url);
    this.worker.onmessage = ({ data }) => this.hear(data);
    this.worker.onerror = (e) => trouble(e.message || 'The simulator could not start in this browser.');
    this.saveKey = `eeprom:${current}:${this.n}`;
    const saved = store.get(this.saveKey);
    this.worker.postMessage({ type: 'start', wasm: sketch.wasm, inputs: { ...inputs }, saved: saved && Uint8Array.from(saved) });
  }
  stop() {
    this.worker?.terminate();
    this.worker = null;
  }
  send(type, ...args) { this.worker?.postMessage({ type, args }); }

  hear(m) {
    if (m.type === 'view') this.draw(m.view);
    else if (m.type === 'sound') {
      speaker.play(this.n, m.sound, m.rate);
      let loud = 0;
      for (const s of m.sound) loud = Math.max(loud, Math.abs(s));
      this.ripple.setAttribute('opacity', loud > 100 ? 0.25 + 0.6 * loud / 16000 : 0);
    } else if (m.type === 'ir') boards.forEach((b) => { if (b !== this) b.send('code', m.address, m.command); });
    else if (m.type === 'serial' && m.port) boards.forEach((b) => { if (b !== this) b.send('letter', 1, m.letter, m.baud); });
    else if (m.type === 'serial') { if (!this.n) printLetter(m.letter); }
    else if (m.type === 'saved') store.set(this.saveKey, [...m.bytes]);
    else if (m.type === 'crashed') trouble(m.message);
  }

  draw(view) {
    this.red.forEach((el, i) => el.setAttribute('opacity', view.red >> i & 1));
    this.rgb.forEach((el, i) => {
      const l = lamp(view.rgb.subarray(i * 4, i * 4 + 4));
      el.setAttribute('opacity', l ? l.opacity : 0);
      if (l) el.setAttribute('fill', l.fill);
    });
    for (const el of this.segments) {
      const [side, bit] = el.dataset.seg;
      el.setAttribute('fill', (side === 'L' ? view.left : view.right) >> bit & 1 ? '#3a3230' : '#ff3626');
    }
    this.ir.setAttribute('opacity', view.irOn / 255);
    this.pico.setAttribute('opacity', view.picoLed / 255);
    drawScreen(this.canvas, view);
    if (!this.n) drawExtras(view);
  }

  // Shows where the knobs, jumpers and the whole board are
  place() {
    for (const [name, [x, y]] of Object.entries(POT_AT))
      this.el.querySelector(`[data-dial="${name}"]`).setAttribute('transform', `rotate(${inputs[name] * 270 - 135} ${x} ${y})`);
    this.el.querySelector('[data-cap="jp1Light"]').setAttribute('x', inputs.jp1Light ? 71 : 68.3);
    this.el.querySelector('[data-cap="jp3Mic"]').setAttribute('y', inputs.jp3Mic ? 131.4 : 134.1);
    this.el.style.transform = inputs.tiltX || inputs.tiltY || inputs.turnZ
      ? `rotateX(${-inputs.tiltX * 0.75}deg) rotateY(${inputs.tiltY * 0.75}deg) rotateZ(${-inputs.turnZ}deg)` : '';
  }

  press(name, down) {
    const el = this.el.querySelector(`[data-part="${name}"]`);
    if (el.classList.contains('down') === down) return;
    el.classList.toggle('down', down);
    this.send('press', name, down);
  }
  turnKnob(clicks) {
    this.knobAngle += clicks * 360 / CLICKS_PER_TURN;
    this.knob.setAttribute('transform', `rotate(${this.knobAngle} ${ENCODER})`);
    this.send('turn', clicks);
  }

  wireButton(el) {
    const name = el.dataset.part;
    el.addEventListener('pointerdown', (e) => {
      if (e.button) return;
      e.preventDefault();
      el.setPointerCapture(e.pointerId);
      this.press(name, true);
    });
    for (const type of ['pointerup', 'pointercancel', 'blur']) el.addEventListener(type, () => this.press(name, false));
    el.addEventListener('keydown', (e) => { if (e.key === ' ' || e.key === 'Enter') e.preventDefault(), this.press(name, true); });
    el.addEventListener('keyup', (e) => { if (e.key === ' ' || e.key === 'Enter') this.press(name, false); });
    if (name === 'push') el.addEventListener('wheel', (e) => this.wheel(e, 'turn'), { passive: false });
  }
  wheel(e, name) {
    e.preventDefault();
    this.rolled = (this.rolled ?? 0) + (e.deltaMode ? e.deltaY * 30 : e.deltaY);
    const steps = Math.trunc(this.rolled / 40);
    if (!steps) return;
    this.rolled -= steps * 40;
    this.turnBy(name, -steps);
  }
  turnBy(name, steps) {
    if (name === 'turn') this.turnKnob(steps);
    else set(name, Math.min(1, Math.max(0, inputs[name] + steps * 0.02)));
  }
  wireTurn(el) {
    const name = el.dataset.part, center = name === 'turn' ? ENCODER : POT_AT[name];
    const angle = (e) => {
      const svg = el.ownerSVGElement, p = new DOMPoint(e.clientX, e.clientY).matrixTransform(svg.getScreenCTM().inverse());
      return Math.atan2(p.y - center[1], p.x - center[0]) * 180 / Math.PI;
    };
    let last = null, left = 0;
    el.addEventListener('pointerdown', (e) => {
      if (e.button) return;
      el.setPointerCapture(e.pointerId);
      last = angle(e), left = 0;
    });
    el.addEventListener('pointermove', (e) => {
      if (last === null) return;
      const now = angle(e), moved = (now - last + 540) % 360 - 180;
      last = now;
      if (name !== 'turn') return set(name, Math.min(1, Math.max(0, inputs[name] + moved / 270)));
      left += moved;
      const clicks = Math.trunc(left / (360 / CLICKS_PER_TURN));
      if (clicks) left -= clicks * 360 / CLICKS_PER_TURN, this.turnKnob(clicks);
    });
    for (const type of ['pointerup', 'pointercancel']) el.addEventListener(type, () => { last = null; });
    el.addEventListener('wheel', (e) => this.wheel(e, name), { passive: false });
    el.addEventListener('keydown', (e) => {
      const steps = { ArrowRight: 1, ArrowUp: 1, ArrowLeft: -1, ArrowDown: -1 }[e.key];
      if (steps) e.preventDefault(), e.stopPropagation(), this.turnBy(name, steps);
    });
  }
}

// ------------------------------------------------------------ The panel beside the board

const slider = (name) => {
  const s = SLIDERS[name];
  return `<label class="slide"><span>${s.name}</span><input type="range" id="in-${name}" data-input="${name}" min="${s.from}" max="${s.to}" step="${s.step}" value="${inputs[name]}"><output>${s.say(inputs[name])}</output></label>`;
};
const control = (title, inside) => `<div class="control"><h2>${title}</h2>${inside}</div>`;
const REMOTE = [['Power', 0x08, 'power'], ['Vol −', 0x03], ['Vol +', 0x02], ['1', 0x11], ['2', 0x12], ['3', 0x13], ['4', 0x14], ['5', 0x15], ['6', 0x16]];

function showControls() {
  const parts = [];
  if (uses.oled) parts.push(control('OLED screen, up close', '<canvas id="screen" width="128" height="64"></canvas>'));
  const pots = ['pot1', 'pot2', 'pot3'].filter((p) => uses[p]);
  if (pots.length) parts.push(control(pots.length > 1 ? 'Knobs' : 'Knob', pots.map(slider).join('')));
  if (uses.light) parts.push(control('Light in the room', slider('light')));
  if (uses.celsius) parts.push(control('Temperature sensor', slider('celsius') + (uses.relay ? '' : '<div class="row"><button type="button" id="pinch">Pinch it with warm fingers</button></div>')));
  if (uses.tilt) parts.push(control('Tilt the board', `<div class="row"><div id="pad" tabindex="0" role="application" aria-label="Tilt pad. Use the arrow keys."><i></i></div>
    <button type="button" id="level">Lay it flat</button></div>${slider('turnZ')}<p>Drag the dot to push that side of the board down.</p>`));
  if (uses.mic) parts.push(control('Make some noise', `<div class="row"><button type="button" id="clap">Clap</button><button type="button" id="whistle">Whistle (hold)</button></div>
    <label class="slide"><span>Pitch</span><input type="range" id="pitch" min="600" max="3500" step="10" value="1200"><output>1200 Hz</output></label>`));
  if (uses.remote && !uses.two) parts.push(control('TV remote', `<div id="remote">${REMOTE.map(([name, code, kind]) => `<button type="button" data-code="${code}" class="${kind ?? ''}">${name}</button>`).join('')}</div>`));
  if (uses.paper) parts.push(control('White paper', '<label class="check"><input type="checkbox" id="in-paper" data-input="paper"><span>Hold white paper in front of the infrared LED</span></label>'));
  if (uses.battery) parts.push(control('Battery', `<label class="check"><input type="checkbox" id="has-battery" checked><span>Battery connected</span></label>${slider('battery')}`));
  if (uses.relay) parts.push(control('Heater relay on GP15', '<p id="relay">Off</p>'));
  parts.push('<div class="control" id="servo-box" hidden><h2>Servo</h2><svg id="servo" viewBox="0 0 100 100" role="img" aria-label="Servo motor"><rect x="28" y="20" width="44" height="72" rx="4" fill="#2d6fc9"/><circle cx="50" cy="38" r="15" fill="#245aa5"/><g id="horn"><rect x="45" y="4" width="10" height="38" rx="5" fill="#fff" stroke="#8a8f94"/></g><circle cx="50" cy="38" r="3.5" fill="#8a8f94"/></svg></div>');
  parts.push('<div class="control" id="lcd-box" hidden><h2>LCD in the 5 V I2C socket</h2><div class="lcd" id="lcd"></div></div>');
  const keys = [['up', '↑'], ['down', '↓'], ['left', '←'], ['right', '→']].filter(([b]) => uses[b]).map(([, k]) => k);
  const knob = [uses.turn && '<kbd>A</kbd> and <kbd>D</kbd> turn the rotary knob', uses.push && '<kbd>S</kbd> presses it'].filter(Boolean).join(', ');
  const lines = [keys.length && `${keys.map((k) => `<kbd>${k}</kbd>`).join(' ')} ${keys.length > 1 ? 'press the buttons' : 'presses the button'}.`, knob && `${knob}.`].filter(Boolean);
  if (lines.length) parts.push(control('Keyboard', `<p>${lines.join(' ')}</p>`));
  $('controls').innerHTML = parts.join('');
  placePad();
  wireControls();
}

function placePad() {
  const dot = $('pad')?.firstElementChild;
  if (dot) dot.style.left = `${50 + inputs.tiltY / 80 * 42}%`, dot.style.top = `${50 + inputs.tiltX / 80 * 42}%`;
}

function wireControls() {
  document.querySelectorAll('#controls [data-input]').forEach((el) => {
    el.oninput = () => set(el.dataset.input, el.type === 'checkbox' ? Number(el.checked) : +el.value);
  });
  const on = (id, type, f) => $(id)?.addEventListener(type, f);
  on('pinch', 'click', () => {
    // Fingers warm it over a few seconds, and it cools down again on its own
    clearInterval(pinching);
    const start = performance.now(), from = Math.min(inputs.celsius, 24);
    pinching = setInterval(() => {
      const s = (performance.now() - start) / 1000;
      const warm = s < 8 ? 1 - Math.exp(-s / 2) : Math.exp(-(s - 8) / 5);
      set('celsius', Math.round((from + (33.5 - from) * warm) * 10) / 10);
      if (s > 30) clearInterval(pinching);
    }, 200);
  });
  on('in-celsius', 'pointerdown', () => clearInterval(pinching));
  on('level', 'click', () => ['tiltX', 'tiltY', 'turnZ'].forEach((k) => set(k, 0)));
  const pad = $('pad');
  if (pad) {
    const move = (e) => {
      const r = pad.getBoundingClientRect(), to = (v) => Math.round(Math.max(-80, Math.min(80, (v - 0.5) / 0.42 * 80)));
      set('tiltY', to((e.clientX - r.left) / r.width)), set('tiltX', to((e.clientY - r.top) / r.height));
    };
    pad.addEventListener('pointerdown', (e) => { pad.setPointerCapture(e.pointerId); move(e); });
    pad.addEventListener('pointermove', (e) => { if (pad.hasPointerCapture(e.pointerId)) move(e); });
    pad.addEventListener('keydown', (e) => {
      const step = { ArrowUp: ['tiltX', -5], ArrowDown: ['tiltX', 5], ArrowLeft: ['tiltY', -5], ArrowRight: ['tiltY', 5] }[e.key];
      if (!step) return;
      e.preventDefault(), e.stopPropagation();
      set(step[0], Math.max(-80, Math.min(80, inputs[step[0]] + step[1])));
    });
  }
  on('clap', 'click', () => boards.forEach((b) => b.send('clap')));
  const pitch = $('pitch');
  const whistle = (down) => set('whistle', down ? +pitch.value : 0);
  on('whistle', 'pointerdown', (e) => { e.currentTarget.setPointerCapture(e.pointerId); whistle(true); });
  for (const type of ['pointerup', 'pointercancel', 'blur']) on('whistle', type, () => whistle(false));
  on('whistle', 'keydown', (e) => { if (e.key === ' ' || e.key === 'Enter') e.preventDefault(), whistle(true); });
  on('whistle', 'keyup', () => whistle(false));
  // Sliding the pitch whistles too, so one finger is enough to go through the rainbow
  on('pitch', 'input', () => {
    pitch.nextElementSibling.textContent = `${pitch.value} Hz`;
    whistle(true);
    clearTimeout(quiet);
    quiet = setTimeout(() => whistle(false), 600);
  });
  on('remote', 'click', (e) => { if (e.target.dataset.code) boards.forEach((b) => b.send('code', 4, +e.target.dataset.code)); });
  on('has-battery', 'change', (e) => { $('in-battery').disabled = !e.target.checked; set('battery', e.target.checked ? 80 : -1); });
}
let pinching, quiet;

// What the first board has outside of its own picture
function drawExtras(view) {
  if ($('screen')) drawScreen($('screen'), view);
  $('servo-box').hidden = !view.servoOn && !$('horn').style.transform;
  if (view.servoOn) $('horn').style.transform = `rotate(${90 - view.servoAngle}deg)`;
  $('lcd-box').hidden = !view.lcdUsed;
  $('lcd').classList.toggle('lit', !!view.lcdLight);
  const text = String.fromCharCode(...view.lcd);
  $('lcd').textContent = `${text.slice(0, 16)}\n${text.slice(16)}`;
  if ($('relay')) $('relay').textContent = view.irOn > 127 ? 'On: the heater is running' : 'Off';
}

const printed = [];
let printTimer = 0;
function printLetter(c) {
  if (c !== 13) printed.push(String.fromCharCode(c));
  if (printed.length > 20000) printed.splice(0, 10000);
  printTimer ||= requestAnimationFrame(() => {
    printTimer = 0;
    const el = $('printed'), atEnd = el.scrollTop + el.clientHeight > el.scrollHeight - 30;
    el.textContent = printed.join('');
    if (atEnd) el.scrollTop = el.scrollHeight;
  });
}

function trouble(message) {
  $('trouble').hidden = !message;
  $('trouble').textContent = message ? `${message} Press Restart to try again.` : '';
  if (message && code.editing) code.say(message, 'bad');
}

// ------------------------------------------------------------ Sketches

// Every example starts with a comment that has a few titled parts
function describe({ source, summary }) {
  const top = /^\s*\/\*([\s\S]*?)\*\//.exec(source)?.[1] ?? '';
  const part = (title) => {
    const found = new RegExp(`\\n\\s*${title}[^\\n:]*:\\s*\\n([\\s\\S]*?)(?=\\n\\s*(?:Purpose|What it does|TODOs|Special Notes)[^\\n]*:\\s*\\n|$)`).exec(top)?.[1] ?? '';
    return found.trim().split(/\n\s*\n/).map((p) => p.replace(/\s+/g, ' ').trim()).filter((p) => p && p !== 'None');
  };
  const say = (list) => list.map((p) => `<p>${escape(p)}</p>`).join('');
  const what = part('What it does'), notes = part('Special Notes'), purpose = part('Purpose');
  return {
    about: `<h2>What it does</h2>${say(what.length ? what : [summary + '.'])}`,
    more: (purpose.length ? `<h2>What it is for</h2>${say(purpose)}` : '') + (notes.length ? `<h2>Good to know</h2>${say(notes)}` : ''),
  };
}

const unpack = (text) => Uint8Array.from(atob(text), (c) => c.charCodeAt(0));

function setBoards(count) {
  while (boards.length > count) {
    const b = boards.pop();
    b.stop(), b.el.remove();
  }
  while (boards.length < count) {
    const b = new BoardView(boards.length);
    boards.push(b);
    $('bench').append(b.el);
  }
  $('bench').classList.toggle('two', count > 1);
  $('two').setAttribute('aria-pressed', count > 1);
  $('two').textContent = count > 1 ? 'Use one board' : 'Add a second board';
  for (const b of boards) b.el.querySelectorAll('.part').forEach((el) => {
    const name = el.dataset.part;
    el.classList.toggle('used', !!uses[name] || (name === 'jp1Light' && (uses.light || uses.pot3)) || (name === 'jp3Mic' && (uses.mic || uses.pot2)));
  });
}

let running; // the compiled sketch that is on the boards
function restart() {
  trouble('');
  printed.length = 0;
  $('printed').textContent = '';
  boards.forEach((b) => b.start({ wasm: running }));
}

function findUses(source) {
  const code = source.replace(/\/\*[\s\S]*?\*\/|\/\/[^\n]*/g, '');
  uses = Object.fromEntries(Object.entries(USES).map(([k, r]) => [k, r.test(code)]));
}

function open(name) {
  current = name;
  const { source, wasm } = SKETCHES[name];
  findUses(source);
  clearInterval(pinching);
  Object.assign(inputs, START, { jp1Light: uses.light && !uses.pot3 ? 1 : 0, jp3Mic: uses.mic && !uses.pot2 ? 1 : 0 });
  $('sketch').value = name;
  const { about, more } = describe(SKETCHES[name]);
  $('about').innerHTML = about;
  $('more').innerHTML = more, $('more').hidden = !more;
  $('monitor').hidden = !uses.serial;
  showControls();
  setBoards(uses.two ? 2 : 1);
  boards.forEach((b) => b.place());
  store.set('sketch', name);
  if (location.hash.slice(1) !== name) history.replaceState(null, '', '#' + name);
  document.title = `${name} - PicoProtoShield simulator`;
  running = unpack(wasm);
  restart();
  code.open(name, source);
}

// Puts someone's own version of the current sketch on the boards. The knobs and everything else stay as they are.
function runOwn(source, wasm) {
  const before = uses;
  findUses(source);
  if (uses.light && !before.light && !uses.pot3) inputs.jp1Light = 1;
  if (uses.mic && !before.mic && !uses.pot2) inputs.jp3Mic = 1;
  $('monitor').hidden = !uses.serial;
  showControls();
  setBoards(uses.two && !before.two ? 2 : boards.length);
  boards.forEach((b) => b.place());
  running = wasm;
  restart();
}

$('sketch').innerHTML = Object.keys(SKETCHES).map((n) => `<option>${n}</option>`).join('');
$('version').textContent = LIBRARY_VERSION;
$('sketch').onchange = (e) => { open(e.target.value); e.target.blur(); };
$('restart').onclick = restart;
$('edit').onclick = () => code.edit(true);
$('done').onclick = () => code.edit(false);
$('compile').onclick = () => code.compile();
$('over').onclick = () => code.startOver();
$('download').onclick = () => {
  const url = URL.createObjectURL(new Blob([editor.text], { type: 'text/plain' }));
  Object.assign(document.createElement('a'), { href: url, download: `${code.name}.ino` }).click();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
};
$('two').onclick = () => { setBoards(boards.length > 1 ? 1 : 2); restart(); };
$('sound').onclick = () => speaker.toggle();
$('send').onsubmit = (e) => {
  e.preventDefault();
  for (const c of new TextEncoder().encode($('letters').value + '\n')) boards[0].send('letter', 0, c);
  $('letters').value = '';
};
speaker.show();
for (const type of ['pointerdown', 'keydown']) addEventListener(type, () => speaker.unlock(), true);

const KEYS = { ArrowUp: 'up', ArrowDown: 'down', ArrowLeft: 'left', ArrowRight: 'right', s: 'push', S: 'push' };
const typing = (e) => e.ctrlKey || e.metaKey || e.altKey || e.target.closest?.('input, select, textarea, pre, .cm-editor');
addEventListener('keydown', (e) => {
  if (typing(e)) return;
  const turn = { a: -1, A: -1, d: 1, D: 1 }[e.key];
  if (turn) return boards[0].turnKnob(turn);
  const button = KEYS[e.key];
  // An arrow key only scrolls the page when the sketch has no use for that button
  if (!button || !uses[button]) return;
  e.preventDefault();
  if (!e.repeat) boards[0].press(button, true);
});
addEventListener('keyup', (e) => { if (KEYS[e.key]) boards[0].press(KEYS[e.key], false); });
addEventListener('blur', () => boards.forEach((b) => Object.values(KEYS).forEach((k) => b.press(k, false))));
addEventListener('hashchange', () => { const name = location.hash.slice(1); if (name !== current && Object.hasOwn(SKETCHES, name)) open(name); });

code.start();
const first = [location.hash.slice(1), store.get('sketch'), 'VerifyBoard'].find((n) => typeof n === 'string' && Object.hasOwn(SKETCHES, n));
open(first);
