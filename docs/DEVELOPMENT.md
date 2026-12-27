# Development

## Build and test

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

The first configure fetches LVGL 9.6.0 (a shallow git clone). To use a local copy: `-DFETCHCONTENT_SOURCE_DIR_LVGL=/path/to/lvgl -DFETCHCONTENT_FULLY_DISCONNECTED=ON`.

Core only, without LVGL: `cmake -S . -B build -DSOS_BUILD_UI=OFF`.

On Windows, MinGW-w64 GCC with Ninja works: `cmake -S . -B build -G Ninja`.

Two tests run:

| Test | What it does |
|---|---|
| `core` | `sos_tests`: Morse table against the ITU vectors, timing unit by unit, flash rate, signal player, power profiles and restore on every stop path against a fake host, brightness, GO, the taps and the lock time (also over the clock's wrap), the film's times against their table, the set strength against its formula, what is kept and carried over, texts. `--table FILE` writes every row as a markdown table |
| `ui_scenario` | `sos_render`: renders every screen in English and German to PNG, taps, holds and drags on the real widgets, checks what moves and where it ends |

## Screenshots

`sos_render OUTPUT_DIR` writes `en-*.png` and `de-*.png` (480 x 800): the sections at rest and playing, a refused character, the note for a transliterated letter, a 64 character text, the two panels, the ruler at 100 %, the page on its way to the signal and back, one flash on and one flash off, the flashlight and the page that slides into it from both sides; and `dock-alone.png`, the Dock on a black screen. `sos_render OUTPUT_DIR en`, `de`, `ways` or `phone` runs one part of it, so the four can run side by side; `ways` compares every movement with and without the pixel engine and looks through LVGL's memory for pictures of a text that should be gone; `phone` has the page end above the Dock and draws only what changed, as the Phone does, and looks in every frame whether the Dock is there: on the way to each light, on the way back and after it. `sos_render --ref OUTPUT_DIR` writes the page in the states that are compared with its template. The committed set is in [screens/](screens/).

## The mock Dock

`sos_dock_mock.c` draws the host's Dock from six pictures made by `tools/gen_dock.py` (starry sky, GO with its glow and word, the chevrons, the two handles). `tools/check_dock.py` measures the rendered `dock-alone.png` against every value of the Dock reference (height, GO, rim, ground, glow, word, chevrons, handles, icons, the common centre line at 46 u) and writes `dock-values.md` and the 2x and 4x zoom pictures; with Python, numpy and Pillow on the machine it runs as the ctest `dock_values`. The last run is in [dock/](dock/).

## Regenerating assets

The generated files are committed. The scripts make them reproducible:

```sh
pip install -r tools/requirements.txt
python tools/gen_icons.py      # assets/icons/*.png
python tools/gen_dock.py FONT_DIR   # assets/dock/*.png, the mock Dock
python tools/gen_assets.py     # ui/images/*.c from the PNGs, the lens as JPEG

npm install lv_font_conv@1.5.3
python tools/gen_fonts.py FONT_DIR node_modules/.bin/lv_font_conv   # ui/fonts/*.c, Inter and the digits of Google Sans Flex
```

The five states of the lens (`assets/lens/*.png`, 480 x 286) are the source and are not generated: they are made from Sascha's own film of the App. `gen_assets.py` writes them as JPEG (quality 95, every pixel with its own colour, no palette) with a table of the part of each row that is not the background.

`FONT_DIR` holds `Inter-Regular.ttf`, `Inter-Medium.ttf`, `Inter-SemiBold.ttf` and `Inter-LICENSE.txt` from https://github.com/rsms/inter, and `SpaceGrotesk-Bold.ttf` from https://github.com/floriankarsten/space-grotesk (only `gen_dock.py` needs it).

## On the Phone

The root `CMakeLists.txt` hands over to `phone/component.cmake` when ESP-IDF builds it (`ESP_PLATFORM`): `core/`, `ui/` without the Dock mock, the App's images and fonts, and `phone/`. The Phone (`main/idf_component.yml`) takes the repository as a component pinned to a commit; its `CONFIG_SIMPLEGO_APP_SOS_LIGHT` leaves it out of a build. The host may offer its own fonts in place of the App's copies (build property `SG_APP_HOST_FONTS`, the same Inter files, sizes, characters and converter options). LVGL 9.6.0 is the version the Phone locks.
