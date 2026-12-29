// Turns an Arduino sketch into C++, like the Arduino IDE does: adds the Arduino.h line, and declares every
// function at the top so that a sketch can use one before it is written.

// Gives back { cpp, lines }. lines[n] is the sketch's line number for line n of the C++, or 0 for an added line.
// (#line would do the same, but it turns off the compiler's warning about a ; right after an if.)
export function sketchToCpp(source) {
  // Blank out comments, text and preprocessor lines, keeping every character's place
  const blank = (s) => s.replace(/[^\n]/g, ' ');
  const plain = source
    .replace(/\/\/[^\n]*|\/\*[\s\S]*?\*\/|"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*'/g, blank)
    .replace(/^[ \t]*#(?:[^\n]*\\\n)*[^\n]*/gm, blank);

  // Keep only what is outside of every { }
  let depth = 0, outside = '';
  for (const c of plain) {
    if (c === '}') depth--;
    outside += depth > 0 && c !== '\n' ? ' ' : c;
    if (c === '{') depth++;
  }

  const found = /(^|[;}])(\s*)((?:[A-Za-z_][\w:<>,]*[\s*&]+)+)([A-Za-z_]\w*)\s*\(([^(){};]*(?:\([^(){};]*\)[^(){};]*)*)\)\s*(?=\{)/g;
  const declared = [];
  let first = -1;
  for (const m of outside.matchAll(found)) {
    const start = m.index + m[1].length + m[2].length;
    if (/^(else|return|struct|class|enum|namespace|template)\b/.test(m[3])) continue;
    if (first < 0) first = start;
    const text = source.slice(start, m.index + m[0].length).trim();
    if (!/=/.test(m[5])) declared.push(text.replace(/\s+/g, ' ') + ';'); // a default value may only be given once
  }
  if (first < 0) first = source.length;
  const before = source.slice(0, first).split('\n'), after = source.slice(first).split('\n');
  return {
    // The spaces keep a function that doesn't start its line in the same column
    cpp: ['#include <Arduino.h>', ...before, ...declared, ' '.repeat(before.at(-1).length) + after[0], ...after.slice(1), ''].join('\n'),
    lines: [0, 0, ...before.map((_, i) => i + 1), ...declared.map(() => 0), ...after.map((_, i) => before.length + i)],
  };
}
