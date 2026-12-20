# Legal overview

## Documents

| Document | Content |
|---|---|
| [../LICENSE](../LICENSE) | GNU Affero General Public License 3.0, for our code |
| [DISCLAIMER.md](DISCLAIMER.md) | disclaimer, English and German |
| [TRADEMARK.md](TRADEMARK.md) | trademark notice, English and German |
| [../SECURITY.md](../SECURITY.md) | how to report vulnerabilities |

## Our code

`core/`, `ui/` (except the generated fonts), `ports/`, `tests/`, `tools/`: AGPL-3.0-only, Copyright IT and More Systems.

The images (`assets/`, `ui/images/`) are drawn by the scripts in `tools/` from nothing but code. They contain no photograph and no third-party artwork. They are under the same licence as the code.

The Morse table is the ITU-R M.1677-1 table (a public standard). The test vectors in `tests/vectors/` were transcribed by hand from that Recommendation.

## Third-party components

| Component | Version | Licence | Where | How it is used | Source |
|---|---|---|---|---|---|
| LVGL | 9.6.0 | MIT | fetched at build time, not in the repository | graphics library for the screens and the PC renderer (the version the Phone firmware locks) | https://github.com/lvgl/lvgl |
| lodepng | bundled in LVGL 9.6.0 | zlib | inside LVGL | PNG encoding for the screenshots | https://github.com/lvandeve/lodepng |
| Space Grotesk Bold | the file the Phone firmware uses | SIL Open Font License 1.1 | `assets/dock/go.png` and `ui/images/sos_img_dock_go.c` (the word "GO" of the mock Dock, as a picture), licence in `assets/dock/OFL-SpaceGrotesk.txt` | the word on GO in the mock Dock | https://github.com/floriankarsten/space-grotesk |
| Inter | the files the Phone firmware uses | SIL Open Font License 1.1 | `ui/fonts/` (glyph data compiled to C arrays), licence in `ui/fonts/OFL-Inter.txt` | the App's typeface | https://github.com/rsms/inter |

## Tools only (not distributed)

| Component | Licence | Use |
|---|---|---|
| lv_font_conv 1.5.3 | MIT | generates `ui/fonts/*.c` |
| numpy | BSD-3-Clause | `tools/gen_lens.py`, `tools/gen_icons.py`, `tools/gen_dock.py`, `tools/check_dock.py` |
| Pillow | HPND | PNG reading and writing in `tools/` |

The AGPL-3.0 and the licences above are compatible: MIT and zlib are permissive; the OFL permits embedding the font in software, as long as the font itself is not sold on its own and keeps its licence text, which it does.

## Open point

None.
