# Simulator

Runs the example sketches on a picture of the PicoProtoShield, in a web browser. Once published it lives at
<https://zachenglish.github.io/PicoProtoShieldLibrary/>. Add a sketch's name to link straight to it, such as
[`#PlayMelody`](https://zachenglish.github.io/PicoProtoShieldLibrary/#PlayMelody).

It is not a remake. The sketches, this library, and Adafruit's screen and LED libraries are the real code, compiled
for the web. Only the Pico and the parts on the board are pretend. So a change to the library or to an example shows
up here too.

| File | What it is |
| --- | --- |
| `core/board.cpp` | The pretend board: pins, time, and every part |
| `core/*.h` | Stand-ins for the Pico's Arduino core and the libraries that talk to the chip itself |
| `build.mjs` | Compiles everything and puts the page in `dist` |
| `test.mjs` | Plays through every example and checks what happens |
| `test-mistakes.mjs` | Compiles sketches with typical beginner's mistakes and checks how they are explained |
| `editor/recipe.js`, `sketch.js` | How a sketch is compiled. The build and the page both use these |
| `editor/mistakes.js` | Turns the compiler's messages into plain words |
| `editor/editor.js` | The code editor ([CodeMirror](https://codemirror.net)) |
| `editor/worker.js`, `files.js` | The compiler, as it runs in the page |
| `page/runtime.js` | Runs one sketch on one board |
| `page/app.js`, `code.js`, `style.css`, `index.html` | The page. `code.js` is the editing part |
| `page/board.webp` | `PicoProtoShield-top.png` from the [board's repository](https://github.com/ZachEnglish/PicoProtoShield), cut to size (Rev 1.7) |

## Building it yourself

Needs [Node](https://nodejs.org) 22 or newer, and git. The compiler comes with `npm ci`.

```sh
cd web
npm ci
npm run build
npm test
```

Then open `web/dist/index.html`. The examples work straight from the disk, but compiling needs a web server, such as
`npx http-server dist`. After changing only `page` or `editor`, `npm run page` is quicker than a whole build.

A new example is picked up by itself. It also needs a test in `test.mjs`.

## Publishing

`.github/workflows/pages.yml` builds, tests and publishes the page after every relevant change on `main`. This needs
one setting, once: **Settings > Pages > Source: GitHub Actions**.

## Good to know

- Two boards on the page hear each other's infrared and are joined by their serial sockets.
- Settings a sketch saves with `EEPROM` are kept in the browser. Nothing is sent anywhere.
- Things take about as long as on a Pico: I2C, sound, the temperature sensor, saving. The sums a sketch does take
  almost no time, so a sketch that calculates a lot runs faster here than on the real board.
- The microphone hears the Clap and Whistle buttons, not the room and not the board's own speaker.
- Not simulated: SPI, `tone()`, more than one core, `LiquidCrystal_I2C` beyond text, and wires moved to other pins.

## Editing sketches

**Edit the code** starts from any example. **Compile** builds the changed sketch inside the browser, with the same
compiler, library and steps as `build.mjs`, and puts it on the board.

- The compiler is Clang, compiled for the web. It is about 28 MB, is downloaded when someone first presses
  **Edit the code**, and is then kept in the browser. After an update only the changed files are downloaded.
- Changed sketches are kept in the browser too, one for each example. **Download** saves one as an `.ino` file.
- `mistakes.js` has a list of patterns, each with an explanation. A message that isn't in the list is shown in the
  compiler's own words. To add one, add its pattern there and a sketch that causes it to `test-mistakes.mjs`.
- Some hints show up although the sketch compiles, such as `if (x = 3)`. They are orange and don't stop anything.
- The Arduino IDE uses a different compiler (GCC), so its messages are worded differently.
