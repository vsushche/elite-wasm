# Elite 1987 in the browser

A small IBM PC emulator written in C and compiled to WebAssembly. It runs the 1987 DOS version of Elite right in a web page.

**Play:** https://vsushche.github.io/elite-wasm/. It is a single page with the emulator and the game already inside.

The rights to Elite belong to its authors and publishers.

## Running

Open the site, or save the page as `index.html` and open that file in a browser. It is a single file and needs no server. The only external resource is two fonts from Google Fonts; offline, the page uses fallback fonts.

The page also has on-screen keys, a CPU speed selector, a pause button (the lamp under the screen), snapshots of the whole machine every minute of play (the last five, with a picture, one click to go back), a sound selector (off, square wave as in 1987, soft, sine, saw or triangle; the wave applies to the tune and to the effects), mouse capture and fullscreen. The ship's top roll and pitch rates are half of the original ones, so it is easier to aim; `MAXTURN` in `src/pc.c` sets the limit (the original is 23). Save files can be downloaded as a backup and restored from it.

## The game image

`elite.bin` is the game's memory right after EXEPACK unpacking: 98,592 bytes, addressed to load at `0810:0000`. It has no header, execution starts at the first byte, and the stack is at `1BFA:03F8`. Game version: `Release:V2 (TF) 8-12-87`.

## What is emulated

Only what the game itself uses:

- the 8086 instructions that occur in its code, without the PF, AF and TF flags
- CGA: 40x25 text and 320x200 graphics, rendered line by line
- timer, speaker, keyboard, mouse, joystick (through a gamepad)
- the required BIOS and DOS functions; save files are stored in IndexedDB

Other programs will most likely not work.

## Controls

| Keys | Action |
|---|---|
| Arrows or Q, A, O, P | Pitch and roll |
| Space | Fire |
| `,` and `.` | Slower, faster |
| T, M, U | Arm, launch, disarm a missile |
| H, J, C | Hyperspace jump, in-system jump, auto-docking |
| I, E, L | Identify target, ECM, anti-ECM |
| B | Energy bomb; also buy at a station |
| S | Sell at a station |
| G | Galactic hyperspace |
| F1–F4 | Launch and trading when docked, views in flight |
| F5–F10 | Charts, system data, prices, commander status, cargo |
| Esc or backquote (`` ` ``) | Disc menu when docked, pause in flight |

During a pause in flight the keys change their meaning: Space resumes, **A ends the game**, S toggles sound, D changes steering damping, Y flips the vertical axis and F1–F10 set the frame rate.

For mouse or joystick control, press Esc at a station, choose M (mouse) or J (joystick), and answer I to "IBM or Amstrad". For the mouse, also turn on mouse capture on the page and click the screen.

To save while docked: Esc, S, name, Enter. To load: Esc, L, name, Enter.

## Build and publish

The site is built by GitHub Actions with the [`build-publish`](.github/workflows/build-publish.yml) workflow. It compiles the page, runs the smoke test and deploys the result to GitHub Pages. `index.html` is not stored in the repository.

The workflow runs on a push to `main` that changes `src/`, `test/`, `build.sh`, `elite.bin` or the workflow itself. It can also be started by hand from the Actions tab.

To build locally you need clang, wasm-ld and python3, plus Node.js for the test:

```sh
./build.sh            # creates index.html
node test/smoke.js    # tests it
```

## Layout

- `src/pc.c`: the emulator
- `src/font.h`: the 8x8 font from SeaBIOS
- `src/index.html`: the page template: screen, buttons, sound, saves
- `elite.bin`: the unpacked game
- `build.sh`: builds `index.html` from the files above
- `test/smoke.js`: runs the game headless, checks that a saved file appears in the disc catalogue, then presses random keys
- `.github/workflows/build-publish.yml`: build, test and publish
