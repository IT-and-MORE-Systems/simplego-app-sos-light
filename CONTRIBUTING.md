# Contributing to SimpleGo SOS Light

Thank you for your interest. Please read the [Code of Conduct](CODE_OF_CONDUCT.md) first.

## Before you start

- Open an issue to discuss larger changes before you write code.
- Security problems go through [SECURITY.md](SECURITY.md), never through a public issue.
- Read [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), above all the host contract in `core/include/sos_host.h`.

## Types of contributions

Bug reports, documentation fixes, translations, tests, and focused code changes are welcome.

## Development setup

| Tool | Version |
|---|---|
| CMake | 3.16 or newer |
| C compiler | C11 (GCC 13 on Ubuntu 24.04 and MinGW-w64 GCC 13 are tested) |
| Ninja | optional |
| LVGL | 9.6.0 (fetched by CMake; the version the Phone firmware locks) |
| Python | 3.11+ with `numpy` and `Pillow`, only to regenerate the images |
| Node | only to regenerate the fonts (`lv_font_conv` 1.5.3) |

See [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md).

## Coding rules

- The core (`core/`) is plain C11, no allocation, no platform headers, no LVGL. The App never switches a radio, a service or the backlight itself: it asks the host through `sos_host.h`.
- The flash rate limit is a safety rule (photosensitivity). A change that lets the unit fall below 200 ms, or lets more than 3 flashes happen in one second, will not be accepted.
- A character without a Morse code is refused at input with a visible hint. It is never dropped silently.
- Expected test values come from the ITU-R M.1677-1 Recommendation (`tests/vectors/`), not from our own code. Timelines in tests are written by hand.
- Every stop path (tap on GO, App closed, lock, error) must ask the host to restore. Add a test for a new path.
- New source files carry an `SPDX-License-Identifier: AGPL-3.0-only` line.
- Third-party code must have a licence compatible with AGPL-3.0 and be listed in [docs/LEGAL.md](docs/LEGAL.md).
- Generated files (`ui/fonts/`, `ui/images/`) are never edited by hand: change the script in `tools/` and run it again.

## Commit style

[Conventional Commits](https://www.conventionalcommits.org): `feat:`, `fix:`, `docs:`, `chore:`, `test:`, `refactor:`, with a scope per module where it helps (`feat(core):`, `feat(ui):`).

## Pull requests

1. Fork and branch from `main`.
2. Describe what changed and how you checked it (`ctest` output; for UI changes the new screenshots).
3. Link the issue, if any.
4. Keep the pull request to one topic.

By contributing you agree that your contribution is licensed under AGPL-3.0.
