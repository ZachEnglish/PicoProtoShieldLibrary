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
| `sketch.cjs` | Turns a sketch into C++, like the Arduino IDE does |
| `build.mjs` | Compiles everything and puts the page in `dist` |
| `test.mjs` | Plays through every example and checks what happens |
| `page/runtime.js` | Runs one sketch on one board |
| `page/app.js`, `style.css`, `index.html` | The page |
| `page/board.webp` | `PicoProtoShield-top.png` from the [board's repository](https://github.com/ZachEnglish/PicoProtoShield), cut to size (Rev 1.6) |

## Building it yourself

Needs [Node](https://nodejs.org) 22 or newer, and git. The compiler comes with `npm ci`.

```sh
cd web
npm ci
npm run build
npm test
```

Then open `web/dist/index.html`. It works straight from the disk, without a web server. After changing only the page,
`npm run page` is quicker than a whole build.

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

## Editing sketches on the page, later

The page only shows the code for now. The compiler used by `build.mjs` is Clang compiled for the web, so it can run
in a browser too, with the same steps: `sketchToCpp`, compile, link with `board.a`, and Asyncify. The compiler is a
download of about 25 MB, which should wait until someone presses Edit.
