<p align="center"><img src=".github/assets/simplego_sos-light_banner.png" alt="SimpleGo SOS Light" width="100%"></p>

<h1 align="center">SimpleGo SOS Light</h1>

<p align="center"><strong>A light signal App for the SimpleGo Phone: no bars, still a signal.</strong></p>
<p align="center">It flashes SOS or your own Morse text across the whole screen, or simply shines as a flashlight. It needs no network, and can pause radios and background apps to save power meanwhile.</p>

<p align="center">
  <img src="https://img.shields.io/badge/license-AGPL--3.0-blue" alt="License AGPL-3.0">
  <img src="https://img.shields.io/badge/version-0.1.0--alpha-orange" alt="Version 0.1.0-alpha">
  <img src="https://img.shields.io/badge/platform-PC%20%7C%20ESP32--P4%20(planned)-lightgrey" alt="Platform">
</p>

## State

**The core and the screens are tested on a PC; the SimpleGo Phone builds them as an App.** The folder `phone/` connects the App to the Phone's App host: its page, GO, the host's side of `sos_host.h`, what it stores, and what the Store says about it. The Phone firmware takes this repository as an ESP-IDF component. The PC tests still use a fake host.

## What it is

SOS Light turns the screen into a signal light. Hold GO for a second: the lens fills with light, the page parts, and from then on there is nothing on the screen but white or black. A double tap anywhere ends it.

| Part | What it does |
|---|---|
| SOS | the distress prosign `...---...` as full-screen flashes, repeated until you end it. The page plays the message with a glass lens before you send anything |
| Flashlight | one tap on its name, on its lamp, or GO held for a second: the lens grows into white and the screen stays white, without a dark pause and without a flash. It ends like the signal |
| Custom Morse | your own text (up to 64 characters), with the live Morse pattern; ä, ö, ü and ß (also upper case) are sent as AE, OE, UE, SS, with a note under the field; any other character without a Morse code is refused with a hint that names it, never dropped |
| Brightness | 10 % to 100 %, default 80 %; used as the backlight level for the flashes and the flashlight, the previous level is restored afterwards. The lens and the row below it show the strength while you move the ruler, in Flashlight always |
| Power profile | Normal (nothing paused), Saver (background apps suspended), Reserve (Wi-Fi, Bluetooth and background apps paused: fully offline while you signal) |
| How the signal ends | the same for the flashlight: a double tap (default) or a triple tap, and if you like no touch at all for the first 1, 5, 15 or 1 to 120 minutes |

The App never switches a radio or the backlight itself. It asks the host through [core/include/sos_host.h](core/include/sos_host.h), and asks for everything to be restored on every way the signal can end: the taps, the App closed, a lock, an error. If the App ends without asking, the host restores by itself.

## Safety

- **Light only. No emergency call.** See [docs/DISCLAIMER.md](docs/DISCLAIMER.md).
- The unit is 200 ms (fixed) and cannot go lower: at most 2.5 flashes per second, never more than 3 in any second (photosensitivity). The tests check every character against that limit.

## Screens

English and German screenshots of every screen are in [docs/screens/](docs/screens/): the three sections, the refused-character hint, the note for ä ö ü ß, the two panels, the way to the signal and back, one flash on and one flash off, the section Flashlight on its way into light. The Dock in them is a mock of the host's Dock, built to the Dock reference and measured against it ([docs/dock/](docs/dock/)).

## Getting started

Needs CMake 3.16+, a C11 compiler (GCC or Clang; MinGW on Windows works) and network access for LVGL on the first configure.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

`build/shots/` then holds the rendered screens. Core only, without LVGL: `-DSOS_BUILD_UI=OFF`.

## Documentation

| Document | Content |
|---|---|
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | parts, data flow, timing, the host contract, trust boundaries |
| [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) | build, tests, regenerating images and fonts |
| [docs/LEGAL.md](docs/LEGAL.md) | third-party components and their licences |
| [docs/DISCLAIMER.md](docs/DISCLAIMER.md) | disclaimer (EN/DE) |
| [docs/TRADEMARK.md](docs/TRADEMARK.md) | trademark notice (EN/DE) |

## Licence

| Part | Licence |
|---|---|
| Our code (`core`, `ui`, `ports`, `tests`, `tools`), the pictures of the lens and the generated images | GNU AGPL-3.0 ([LICENSE](LICENSE)) |
| Inter typeface (`ui/fonts`, glyph data) | SIL Open Font License 1.1 (`ui/fonts/OFL-Inter.txt`) |
| Google Sans Flex, the digits of one number (`assets/fonts`, `ui/fonts`) | SIL Open Font License 1.1 (`ui/fonts/OFL-GoogleSansFlex.txt`) |
| LVGL (fetched at build time) | MIT |

See [docs/LEGAL.md](docs/LEGAL.md).

## Acknowledgments

[LVGL](https://github.com/lvgl/lvgl) for the graphics library, [Inter](https://github.com/rsms/inter) by Rasmus Andersson, and the ITU-R Recommendation M.1677-1 (International Morse code).

---

<p align="center">
  <i>SimpleGo is an independent open-source project by IT &amp; MORE Systems, Recklinghausen, Germany.</i><br>
  <i>It is not affiliated with or endorsed by any third party. See <a href="docs/DISCLAIMER.md">docs/DISCLAIMER.md</a> for full legal notices.</i>
</p>
