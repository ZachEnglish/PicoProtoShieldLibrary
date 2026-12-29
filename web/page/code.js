// The code under the board, and editing it. The compiler is a big download, so it waits until someone edits.
'use strict';

const compiler = {
  // Downloads the compiler and starts it. Only the first call does the work. told(done, total) hears how it goes, in bytes.
  start(told) {
    this.told = told;
    this.started ??= this.load().catch((e) => { this.started = null; throw e; });
    return this.started;
  },
  async load() {
    if (location.protocol === 'file:') throw new Error('Compiling only works when this page comes from a web server, not straight from the disk.');
    // Kept in the browser, so that it only has to come once. Some private windows don't allow that.
    let kept = null;
    try { kept = await caches.open('pps-compiler'); } catch { /* download it every time */ }
    const total = COMPILER_FILES.reduce((sum, f) => sum + f.size, 0), addresses = [];
    let done = 0;
    const files = Object.fromEntries(await Promise.all(COMPILER_FILES.map(async ({ name, hash }) => {
      const address = new URL(`compiler/${name}.bin?${hash}`, document.baseURI).href;
      addresses.push(address);
      let answer = await kept?.match(address).catch(() => null);
      const isNew = !answer;
      answer ??= await fetch(address).catch(() => null);
      if (!answer?.ok) throw new Error('The compiler could not be downloaded. Check the internet connection, then press Compile again.');
      const parts = [], reader = answer.body.getReader();
      for (let part; !(part = await reader.read()).done;) {
        parts.push(part.value);
        this.told?.(done += part.value.length, total);
      }
      const blob = new Blob(parts);
      if (isNew) await kept?.put(address, new Response(blob)).catch(() => {});
      return [name, blob];
    })));
    // Versions from before the last update
    for (const old of await kept?.keys().catch(() => []) ?? []) if (!addresses.includes(old.url)) kept.delete(old);

    const { 'worker.js': program, ...rest } = files;
    const text = await new Response(program.stream().pipeThrough(new DecompressionStream('gzip'))).blob();
    const url = URL.createObjectURL(new Blob([text], { type: 'text/javascript' }));
    this.worker = new Worker(url, { type: 'module' });
    await this.next();
    URL.revokeObjectURL(url);
    this.worker.postMessage({ files: rest });
  },
  next() {
    return new Promise((resolve, reject) => {
      this.worker.onmessage = ({ data }) => (data.trouble ? reject(new Error(data.trouble)) : resolve(data));
      this.worker.onerror = (e) => { e.preventDefault(); reject(new Error(e.message || 'it did not start')); };
    }).catch((e) => {
      // Start fresh next time
      this.worker.terminate();
      this.started = null;
      throw new Error(`The compiler stopped working in this browser (${e.message}). Press Compile to try again.`);
    });
  },
  // Gives back { wasm, mistakes }, without wasm when the sketch has a real mistake
  async compile(source, told) {
    await this.start(told);
    this.worker.postMessage({ source });
    return this.next();
  },
};

let editor;
const code = {
  name: '', example: '', editing: false, busy: false,

  start() {
    editor = Editor.createEditor($('editor'), { change: (text) => this.changed(text), compile: () => this.compile() });
  },

  // Shows an example, or the version of it that was kept from last time
  open(name, example) {
    Object.assign(this, { name, example });
    this.show();
  },
  get draft() { return store.get('draft:' + this.name); },
  show() {
    const { draft } = this;
    const text = (this.editing && draft) || this.example;
    if (editor.text !== text) editor.text = text;
    editor.look(/^\s*\/\*[\s\S]*?\*\/\s*/.exec(text)?.[0].length ?? 0); // skip the long comment at the top
    this.list([]);
    $('edit').textContent = draft ? 'Continue your edit' : 'Edit the code';
    $('over').disabled = !draft;
    if (this.editing) this.say(draft ? 'This is your version from before. Press Compile to put it on the board.' : 'Change something, then press Compile to see it on the board.');
  },
  edit(yes) {
    this.editing = yes;
    document.body.classList.toggle('editing', yes);
    const main = document.querySelector('main');
    if (yes) main.append($('code')); // next to the board
    else main.after($('code')); // under it
    $('reading').hidden = yes, $('tools').hidden = !yes, $('status').hidden = !yes, $('edit').hidden = yes;
    if (yes) $('tools').prepend($('picker'));
    else $('side').prepend($('picker'));
    editor.lock(!yes);
    if (yes) {
      this.show();
      $('code').scrollIntoView();
      editor.focus();
      compiler.start((done, total) => this.progress(done, total)).then(() => this.progress(1, 1), (e) => { if (!this.busy) this.say(e.message, 'bad'); });
    } else {
      open(this.name); // back to the example as it is
      scrollTo(0, 0);
    }
  },
  changed(text) {
    store.set('draft:' + this.name, text === this.example ? null : text);
    $('over').disabled = text === this.example;
    if (this.kind === 'good') this.say('You have changed the code. Press Compile to put it on the board.');
  },
  startOver() {
    editor.replace(this.example);
    open(this.name);
    this.say('This is the example again. To get your version back, press Ctrl+Z in the code.');
  },

  say(text, kind = '') {
    this.said = text;
    this.kind = kind;
    this.progress();
  },
  // The first time, the download shows along with whatever else there is to say
  progress(done = this.got, total = this.size) {
    Object.assign(this, { got: done, size: total });
    const mb = (bytes) => Math.round(bytes / 1e6), waiting = done < total;
    $('status').textContent = this.said + (waiting ? ` Getting the compiler: ${mb(done)} of ${mb(total)} MB. This is only needed once.` : '');
    $('status').className = this.kind;
  },

  async compile() {
    if (this.busy) return;
    const { name } = this, source = editor.text;
    this.busy = true;
    $('compile').disabled = true;
    this.say('Compiling...');
    try {
      const { wasm, mistakes } = await compiler.compile(source, (done, total) => this.progress(done, total));
      if (name !== this.name || !this.editing) return; // went on to something else
      this.list(editor.text === source ? mistakes : []);
      if (mistakes.length) editor.look(mistakes[0].from);
      const count = `${mistakes.length} ${mistakes.length === 1 ? 'thing' : 'things'}`;
      if (!wasm) return this.say(`${count} to fix. ${mistakes.length > 1 ? 'Start with the first one, because it may be causing the others. ' : ''}Until then, the board keeps running what it had.`, 'bad');
      runOwn(source, wasm);
      this.say(mistakes.length ? `Your version is on the board. ${count} may not do what you meant.` : 'Your version is on the board.', 'good');
    } catch (e) {
      this.say(e.message, 'bad');
    } finally {
      this.busy = false;
      $('compile').disabled = false;
    }
  },

  list(mistakes) {
    editor.show(mistakes, (m) => this.explain(m));
    $('mistakes').hidden = !mistakes.length;
    $('mistakes').replaceChildren(...mistakes.map((m) => {
      const item = document.createElement('li'), button = document.createElement('button');
      button.type = 'button';
      button.className = m.serious ? '' : 'hint';
      button.append(this.explain(m, `Line ${m.line}`));
      button.onclick = () => editor.goTo(m);
      item.append(button);
      return item;
    }));
  },
  explain(m, title) {
    const el = document.createElement('span');
    el.className = 'mistake';
    if (title) el.append(Object.assign(document.createElement('b'), { textContent: title }));
    el.append(m.text);
    if (m.said !== m.text) el.append(Object.assign(document.createElement('small'), { textContent: `The compiler says: ${m.said}` }));
    return el;
  },
};
