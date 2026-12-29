// Reads what the compiler printed about a sketch and says it in words that someone new to programming can
// use: what is wrong, where, and what to try. The compiler's own words stay with it as "said".

const word = /[A-Za-z_0-9\u0080-\uffff]/;

// ------------------------------------------------------------ The parts of a sketch

// The sketch with comments, text and # lines blanked out, keeping every character's place
function plain(source) {
  return source.replace(/\/\/[^\n]*|\/\*[\s\S]*?(?:\*\/|$)|"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*'|^[ \t]*#[^\n]*/gm, (s) => s.replace(/[^\n]/g, ' '));
}

// The { that is most likely missing its }. The compiler only finds out at the very end, but a } that isn't
// lined up with its { usually shows where it went wrong.
function openBrace(source) {
  const code = plain(source), open = [];
  const indent = (at) => /^[ \t]*/.exec(code.slice(code.lastIndexOf('\n', at - 1) + 1))[0].replace(/\t/g, '    ').length;
  const alone = (at) => !code.slice(code.lastIndexOf('\n', at - 1) + 1, at).trim();
  let suspect = -1;
  for (let i = 0; i < code.length; i++) {
    if (code[i] === '{') open.push(i);
    if (code[i] !== '}' || !open.length) continue;
    const start = open.pop();
    if (suspect < 0 && alone(i) && indent(i) < indent(start)) suspect = start;
  }
  if (!open.length) return -1;
  return suspect < 0 ? open.at(-1) : suspect;
}

// Is this place outside of every { }?
function outside(source, at) {
  let depth = 0;
  for (const c of plain(source).slice(0, at)) depth += c === '{' ? 1 : c === '}' ? -1 : 0;
  return depth <= 0;
}

// Every function a sketch can call on the board, from the library's own header
function boardFunctions(header) {
  const inside = header.slice(header.search(/class PicoProtoShield\s*\{/)).split(/^\s*private:/m)[0];
  return new Set([...inside.matchAll(/^ {4}[A-Za-z_][\w:<> ]*[\s*&]+(\w+)\s*\(/gm)].map((m) => m[1]));
}

// The one with the fewest letters to change, if any is close
function nearest(name, names) {
  let best, fewest = Math.max(2, name.length / 3) + 0.5;
  for (const other of names) {
    let row = Array.from({ length: other.length + 1 }, (_, i) => i);
    for (let i = 1; i <= name.length; i++) {
      const next = [i];
      for (let j = 1; j <= other.length; j++) next[j] = Math.min(row[j] + 1, next[j - 1] + 1, row[j - 1] + (name[i - 1].toLowerCase() !== other[j - 1].toLowerCase()));
      row = next;
    }
    if (row.at(-1) < fewest) fewest = row.at(-1), best = other;
  }
  return best;
}

// ------------------------------------------------------------ In plain words

// Each one is a pattern for the compiler's message, and a function that explains it. The function gets what the
// pattern found, and s: the line's text, what comes before and after the mistake, the compiler's notes, and more.
// It gives back text, or { text, at } when a better place to look is known.
const WORDS = [
  // Punctuation
  [/^expected ';' in 'for' statement/, () => 'A for loop needs a ; between its three parts, not a comma: for (int i = 0; i < 10; i++)'],
  [/^expected ';' after (struct|class|enum|union)/, (m) => `A ${m[1]} needs a ; after its closing }.`],
  [/^expected ';'/, (m, s) => (s.after.trim()
    ? 'Something is missing here. Is it a ; to end the statement, or a . or a + between these two words?'
    : 'This line needs a ; at the end.')],
  [/^expected '\}'/, (m, s) => {
    const at = openBrace(s.source);
    return { text: 'This { never gets its closing }. Add a } where this block should end.', at: at < 0 ? s.noteAt : at };
  }],
  [/^function definition is not allowed here/, (m, s) => {
    const at = openBrace(s.source);
    if (at < 0) return 'A function can\'t be written inside of another function. Move it below the } that ends the other one, or check for a } in the wrong place above.';
    return { text: 'This { never gets its closing }, so the function after it looks like a part of it. Add a } where this block should end.', at };
  }],
  [/^extraneous closing brace/, () => 'This } has no { to go with it. Remove it, or look for one } too many in the lines above.'],
  [/^expected '\)'/, (m, s) => (/^\s*[\w"]/.test(s.after)
    ? 'Something is missing here. Is it a comma between two values, or a closing )?'
    : 'There is a ( without its closing ). Every ( needs a ).')],
  [/^expected '\]'/, () => 'There is a [ without its closing ]. Every [ needs a ].'],
  [/^expected '\('/, (m, s) => `A ( is missing here. ${/\b(if|while|for|switch)\b/.test(s.line) ? 'What to check goes in ( ), like if (x > 3)' : ''}`.trim()],
  [/^extraneous '\)'/, () => 'There is one ) too many here.'],
  [/^missing terminating/, (m, s) => `This text never ends. Put a ${s.at === '\'' ? '\'' : '"'} after the last letter.`],
  [/^unterminated \/\*/, () => 'This comment never ends, so everything after it is ignored. Put a */ where it should end.'],
  [/^multi-character|^character constant too long/, () => 'Text goes in "double quotes". Single quotes are only for one letter, like \'A\'.'],
  [/^unexpected character <U\+20(1[89CD])>|^character <U\+20(1[89CD])>/, () => 'These are curly quotes, often copied from a web page or a document. Type them again as plain " quotes.'],
  [/^unexpected character/, () => 'This character can\'t be used in code. Delete it and type it again.'],
  [/^expected expression/, (m, s) => {
    if (/^else\b/.test(s.after)) return 'This else has no if. Check for a ; right after the if ( ), or for a missing { or } above.';
    if (/^=?[<>]/.test(s.after) && /=\s*$/.test(s.before)) return 'The two signs are the wrong way around. Write >= or <= with the = last.';
    if (/^\//.test(s.after)) return 'A comment starts with two slashes: //';
    if (/^[;)]/.test(s.after)) return 'Something is missing before this. A value should go here.';
    return `${LOST} Look for something missing or extra just before this spot.`;
  }],
  [/^expected (statement|unqualified-id)/, (m, s) => (outside(s.source, s.from)
    ? 'This doesn\'t belong outside of a function. Check for a } too many above, or move this into setup() or loop().'
    : `${LOST} Look for something missing or extra just before this spot.`)],
  [/^unexpected ';' before/, (m, s) => (s.notes.some((n) => /expanded from macro/.test(n))
    ? 'The #define for this ends with a ; and it shouldn\'t. Remove the ; from the #define line.' : 'This ; doesn\'t belong here.')],

  // Names
  [/^use of undeclared identifier '(.*?)'; did you mean '(.*?)'/, (m) => didYouMean(m[1], m[2])],
  [/^unknown type name '(.*?)'; did you mean '(.*?)'/, (m) => didYouMean(m[1], m[2])],
  [/^no member named '(.*?)' in '(.*?)'; did you mean '(.*?)'/, (m) => didYouMean(m[1], m[3])],
  [/^use of undeclared identifier '(.*?)'/, (m, s) => {
    const name = m[1], called = s.after.slice(name.length).trimStart().startsWith('(');
    if (s.board.has(name)) return `${name} is something the board does, so it needs the board's name in front: ${s.pps}.${name}${called ? '' : '()'}`;
    const close = called && nearest(name, s.board);
    if (close) return `There is no function called ${name}. Did you mean ${s.pps}.${close}()?`;
    if (/^g_pps$/i.test(name)) return `The board needs to be created first. Put this line above setup(): PicoProtoShield ${name};`;
    if (called) return `There is no function called ${name}. Check the spelling and the capital letters.`;
    return `Nothing is called ${name} here. Check the spelling and the capital letters. If it's a new variable, say what type it is the first time, like int ${name} = 0;`;
  }],
  [/^unknown type name '(.*?)'/, (m, s) => {
    if (m[1] === 'include' || m[1] === 'define') return `This line needs a # in front: #${m[1]}`;
    if (m[1] === 'PicoProtoShield') return 'The library is missing. Put this at the very top: #include "PicoProtoShield.h"';
    if (/^\s*[.(]/.test(s.after.slice(m[1].length)) && outside(s.source, s.from)) return OUTSIDE;
    return `The compiler doesn't know the word ${m[1]}. Check the spelling and the capital letters. If this is a comment, start it with //`;
  }],
  [/^a type specifier is required/, (m, s) => (/^\w+\s*=/.test(s.after)
    ? `A new variable needs its type in front, like int ${s.after.trim().replace(/;?\s*(\/\/.*)?$/, '')};` : OUTSIDE)],
  [/^no member named '(.*?)' in '(.*?)'/, (m, s) => {
    const close = m[2] === 'PicoProtoShield' && nearest(m[1], s.board);
    return `${m[2] === 'PicoProtoShield' ? 'The board' : m[2]} has nothing called ${m[1]}. ${close ? `Did you mean ${close}?` : 'Check the spelling and the capital letters.'}`;
  }],
  [/^'(.*?)' file not found/, (m, s) => (m[1].toLowerCase() === 'picoprotoshield.h'
    ? 'Capital letters matter here: #include "PicoProtoShield.h"' : `The simulator doesn't have ${m[1]}. Check the spelling. Only the libraries that PicoProtoShield itself uses work here.`)],
  [/^invalid preprocessing directive/, () => 'The word after the # is misspelled. It is usually #include or #define.'],
  [/^redefinition of '(.*?)'/, (m, s) => `There are two things called ${m[1]}${s.noteLine ? `. The first one is on line ${s.noteLine}` : ''}. ${/\(/.test(s.after)
    ? 'Rename or remove one.' : `Rename one, or leave out the type to change the one you have: ${m[1]} = ...`}`],

  // Calling functions
  [/^reference to non-static member function must be called/, (m, s) => `To use a function, put ( ) after its name: ${/[\w.>-]*$/.exec(s.before)[0]}${/^\w*/.exec(s.after)[0]}()`],
  [/^no matching (?:member )?function for call to '(.*?)'/, (m, s) => {
    const wants = [...new Set(s.notes.map((n) => /requires (?:at least |at most )?(\d+|single) argument/.exec(n)?.[1]).filter(Boolean).map((n) => (n === 'single' ? 1 : +n)))].sort((x, y) => x - y);
    const got = s.notes.map((n) => /but (\d+|no) (?:argument|were|was)/.exec(n)?.[1]).find(Boolean);
    if (!wants.length) return `${m[1]} can't work with these values. Check that numbers, text and names are in the right order.`;
    const things = (n) => `${n} value${n === 1 ? '' : 's'}`;
    return `${m[1]} needs ${wants.length > 1 ? `${wants.slice(0, -1).join(', ')} or ${things(wants.at(-1))}` : things(wants[0])} between its ( ), and this gives it ${got === 'no' ? 'none' : got ?? 'a different number'}.`;
  }],
  [/^undefined symbol: (setup|loop)$/, (m, s) => {
    const other = new RegExp(`\\bvoid\\s+(${m[1]})\\s*\\(`, 'i').exec(plain(s.source));
    return other ? { text: `Capital letters matter: this has to be called ${m[1]}, not ${other[1]}.`, at: other.index + other[0].indexOf(other[1]) }
      : { text: `Every sketch needs a ${m[1]}() function, even an empty one: void ${m[1]}() { }`, at: Math.max(0, s.source.trimEnd().length - 1) };
  }],
  [/^undefined symbol: (tone|noTone)\(/, (m, s) => ({ text: `The simulator doesn't have ${m[1]}(). The board's own speaker works with ${s.pps}.${m[1] === 'tone' ? 'speakerTone(440)' : 'speakerStop()'}`, at: Math.max(0, plain(s.source).search(new RegExp(`\\b${m[1]}\\b`))) })],
  [/^undefined symbol: ((\w+)\(.*)/, (m, s) => ({ text: `${m[2]} was announced but never written. Add the function itself, with its { }.`, at: Math.max(0, plain(s.source).search(new RegExp(`\\b${m[2]}\\b`))) })],

  // Values
  [/^cannot initialize .* with an? .value of type '(.*?)'|^assigning to .* from incompatible type '(.*?)'|^incompatible .* conversion/, (m, s) => {
    const kind = /type '([^']*)' with an? .value/.exec(m.input)?.[1] ?? /assigning to '([^']*)'/.exec(m.input)?.[1], from = m[1] ?? m[2] ?? '';
    if (from === 'void') return 'This function doesn\'t give anything back, so there is nothing to store. Call it by itself.';
    if (/char/.test(from)) return `This is text, and it doesn't fit in a variable of type ${kind ?? 'number'}. Text goes in a String, and numbers go without quotes.`;
    return `A value of type ${from} doesn't fit in a variable of type ${kind}.`;
  }],
  [/^cannot assign to variable '(.*?)' with const/, (m) => `${m[1]} is const, which means that it never changes. Remove the const if it should.`],
  [/^member reference base type '(.*?)' is not/, (m) => `A . only works after something with functions of its own, like the board. This is just a value of type ${m[1]}.`],
  [/^member reference type .* is not a pointer/, () => 'Use a . here instead of ->'],
  [/^void function '(.*?)' should not return/, (m) => `${m[1]} is void, so it can't give back a value. Use return; by itself, or change void to the type of the value.`],
  [/^non-void function does not return/, () => 'This function promises to give back a value, but it can reach its end without a return.'],
  [/^'(break|continue)' statement not in/, (m) => `${m[1]} only works inside of a loop${m[1] === 'break' ? ' or a switch' : ''}.`],
  [/^chained comparison/, () => 'Compare one pair at a time: if (1 < x && x < 5)'],

  // It compiles, but it probably doesn't do what was meant
  [/^using the result of an assignment as a condition/, () => 'One = stores a value. Use == to compare two values.'],
  [/^equality comparison result unused/, () => 'Two == compare, and nothing uses the answer. Use one = to store a value.'],
  [/^(if|while|for|switch|else).* has empty body/, (m) => `This ; ends the ${m[1]} right here, so the lines after it are not a part of it. Remove the ;`],
  [/^declaration shadows a variable/, (m, s) => {
    const name = /^\w*/.exec(s.after)[0];
    return `This makes a second ${name} that is only for this block${s.noteLine ? `. The one from line ${s.noteLine} stays the same` : ''}. To change that one, leave out the type: ${name} = ...`;
  }],
  [/^array index (\d+) is past the end/, (m, s) => {
    const size = /\[(\d+)\]/.exec(m.input)?.[1];
    return `This is past the end of the array.${size ? ` It has ${size} places, and counting starts at 0, so the last one is ${size - 1}.` : ''}`;
  }],
  [/implicit conversion from .* to '(\w+)'.* changes value from (.*?) to (.*?)(?: \[|$)/, (m) => `${m[2]} doesn't fit in a ${m[1]}, so it turns into ${m[3]}. Use a bigger type, like int.`],
  [/^variable '(.*?)' is (?:used )?uninitialized/, (m) => `${m[1]} has no value yet, so it could be anything. Give it one when you create it, like ${m[1]} = 0`],
  [/comparison between two arrays|comparison against a string literal/, () => 'This doesn\'t compare the letters. Use a String for text that you want to compare.'],
  [/^all paths through this function will call itself/, () => 'This function calls itself forever, and the board will crash. loop() already repeats by itself.'],
  [/^expression result unused/, () => 'This line works out a value and then doesn\'t use it. Is something missing?'],
];
const LOST = 'The compiler got lost here.';
const OUTSIDE = 'This line is outside of every function. Move it into setup() or loop(). If it already looks like it is inside, there is one } too many above it.';
const didYouMean = (wrong, right) => (wrong.toLowerCase() === right.toLowerCase()
  ? `Capital letters matter: write ${right}, not ${wrong}.` : `There is nothing called ${wrong}. Did you mean ${right}?`);

// ------------------------------------------------------------ Putting it together

// log: everything the compiler printed. source: the sketch. header: PicoProtoShield.h.
// Gives a list of { from, to, line, serious, text, said }, in the order of the sketch.
export function findMistakes(log, source, header) {
  const lines = source.split('\n'), starts = [0];
  for (const l of lines) starts.push(starts.at(-1) + l.length + 1);
  const lineAt = (at) => starts.findLastIndex((s) => s <= at) + 1;
  // The compiler counts columns in bytes, and some letters take more than one
  const place = (line, column) => {
    const text = lines[line - 1] ?? '';
    return Math.min((starts[line - 1] ?? source.length) + new TextDecoder().decode(new TextEncoder().encode(text).slice(0, column - 1)).length, source.length);
  };

  // Each message, with the notes that follow it
  const found = [];
  for (const row of log.split('\n')) {
    const m = /^(.+?):(\d+):(\d+): (fatal error|error|warning|note): (.*)$/.exec(row);
    const linker = /^wasm-ld: error: .*?(undefined symbol: .*)$/.exec(row);
    if (linker) found.push({ file: 'sketch.ino', line: 1, column: 1, serious: true, said: linker[1], notes: [] });
    if (!m) continue;
    const [, file, line, column, kind, said] = m;
    if (kind !== 'note') found.push({ file, line: +line, column: +column, serious: kind !== 'warning', said: said.replace(/ \[-W[\w-]+\]$/, ''), notes: [] });
    else if (found.length) {
      const last = found.at(-1);
      last.notes.push(said);
      if (file === 'sketch.ino') last.noteLine ??= +line, last.noteAt ??= place(+line, +column);
    }
  }

  const board = boardFunctions(header), pps = /\bPicoProtoShield\s+(\w+)/.exec(plain(source))?.[1] ?? 'g_pps';
  const mistakes = [];
  for (const f of found) {
    // A mistake inside a library, or in a line that sketchToCpp added, also shows up in the sketch itself
    if (f.file !== 'sketch.ino') continue;
    if (/^missing terminating/.test(f.said)) f.serious = true;
    let from = place(f.line, f.column), to = 0;
    const start = starts[f.line - 1], line = lines[f.line - 1] ?? '';
    const s = { ...f, source, line, from, at: source[from], before: line.slice(0, from - start), after: line.slice(from - start), board, pps };

    let text = '';
    for (const [pattern, explain] of WORDS) {
      const m = pattern.exec(f.said);
      if (!m) continue;
      const answer = explain(m, s);
      text = answer.text ?? answer;
      if (answer.at >= 0) from = answer.at;
      break;
    }

    // Underline a whole word or a whole piece of text. When something is missing, what comes before it.
    if (from >= source.length || /\s/.test(source[from])) while (from > 0 && (from >= source.length || /\s/.test(source[from]))) from--;
    to = from + 1;
    if (word.test(source[from] ?? '')) {
      while (from > 0 && word.test(source[from - 1])) from--;
      while (to < source.length && word.test(source[to])) to++;
    } else if (source[from] === '"') {
      while (to < source.length && source[to] !== '\n' && !(to > from + 1 && source[to - 1] === '"')) to++;
    } else if (/[=<>!-]/.test(source[from])) {
      while (/[=<>]/.test(source[to] ?? '')) to++;
    }
    if (source[from] === '\n') to = from;
    mistakes.push({ from, to: Math.min(to, source.length), line: lineAt(from), serious: f.serious, text: text || f.said, said: f.said });
  }

  // One mistake often confuses the compiler about the rest of the line, or makes it say the same thing twice
  const best = new Map();
  for (const m of mistakes) {
    const old = best.get(m.line), better = !old || (m.serious && !old.serious) || (/in 'for' statement/.test(m.said) && !/in 'for' statement/.test(old.said));
    if (better) best.set(m.line, m);
  }
  let list = [...best.values()].sort((x, y) => x.from - y.from);
  // Once a sketch has a real mistake, the smaller hints can wait
  if (list.some((m) => m.serious)) list = list.filter((m) => m.serious);
  // Without the library, or after text or a comment that never ends, nothing else makes sense either
  const root = list.find((m) => /^missing terminating|^unterminated \/\*|file not found|^unknown type name '(include|PicoProtoShield)'|^invalid preprocessing/.test(m.said));
  if (root) return [root];
  return list.filter((m, i) => !i || !m.text.includes(LOST));
}
