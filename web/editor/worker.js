// The compiler, in a Web Worker so that the page never freezes. The page sends it the downloaded files once,
// and then { source } for every press of Compile.

import { files } from './files.js'; // has to be first
import { runClang } from '@yowasp/clang';
import binaryen from 'binaryen';
import { CompileError, buildSketch } from './recipe.js';
import { findMistakes } from './mistakes.js';

const quiet = (tool) => (args, input, options) => tool(args, input, { ...options, fetchProgress() {} });
const tools = { runClang: quiet(runClang), binaryen };
let env;

async function compile(source) {
  env ??= await (await fetch('board')).json().then(({ tree, archive }) => ({ tree, archive: Uint8Array.from(atob(archive), (c) => c.charCodeAt(0)) }));
  const read = (log) => findMistakes(log, source, env.tree['PicoProtoShield.h']);
  try {
    const { wasm, log } = await buildSketch(tools, env, source);
    const zip = new Blob([wasm]).stream().pipeThrough(new CompressionStream('gzip')); // like the examples
    return { wasm: new Uint8Array(await new Response(zip).arrayBuffer()), mistakes: read(log) };
  } catch (e) {
    if (!(e instanceof CompileError)) throw e;
    const mistakes = read(e.message);
    // Nothing that points at the sketch itself. Better the compiler's own words than none.
    return { mistakes: mistakes.length ? mistakes : [{ from: 0, to: 0, line: 1, serious: true, text: 'The compiler could not build this sketch.', said: e.message.trim().split('\n')[0] }] };
  }
}

let last = Promise.resolve();
self.addEventListener('message', ({ data }) => {
  if (data.files) return files.resolve(data.files);
  last = last.then(() => compile(data.source)).then(
    (result) => postMessage(result, result.wasm ? [result.wasm.buffer] : []),
    (e) => postMessage({ trouble: String(e?.message ?? e) }),
  );
});
postMessage({ ready: true });
