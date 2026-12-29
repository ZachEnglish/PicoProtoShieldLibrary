// The compiler asks for its files with fetch(). The page has already downloaded them, so hand those over instead.

export const files = {};
const downloaded = new Promise((resolve) => { files.resolve = resolve; });

globalThis.fetch = async (url) => {
  const name = String(url).split('/').at(-1), all = await downloaded;
  if (!all[name]) throw new Error(`${name} is missing`);
  const body = new Blob([all[name]]).stream().pipeThrough(new DecompressionStream('gzip'));
  return new Response(body, { headers: { 'content-type': name.endsWith('.wasm') ? 'application/wasm' : 'application/octet-stream' } });
};
