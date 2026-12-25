# Architecture

SOS Light is a SimpleGo Phone App. It turns the screen into a signal light that flashes SOS or a custom Morse text, needs no network, and can ask the host to save power while it signals.

This repository holds the App core and its screens, built and tested on a PC, and in `phone/` the adapter that makes it an App of the SimpleGo Phone.

## Parts

| Part | Folder | What it does |
|---|---|---|
| Morse encoder | `core/src/sos_morse.c` | ITU-R M.1677-1 table, timing in units, the SOS prosign, custom text checks |
| Signal player | `core/src/sos_player.c` | idle, signalling and stopping states on an injected clock; emits light on and off with timestamps; repeats until stopped |
| App controller | `core/src/sos_app.c` | tabs, the text field's input filter, brightness, power profile, the GO gestures and every stop path |
| Host interface | `core/include/sos_host.h` | the only way the App changes anything outside itself |
| Texts | `core/src/sos_i18n.c` | English and German |
| Screens | `ui/` | LVGL 9 screens: SOS tab, Custom Morse tab, profile choice, signalling screen; the Morse row and the brightness ruler are single custom-drawn objects |
| Dock mock | `ui/sos_dock_mock.c` | a static copy of the host's Dock (starry sky, GO, chevrons, side handles) so the PC screenshots show a whole screen; built to the Dock reference and measured against it by `tools/check_dock.py`. Not part of the App |
| Phone adapter | `phone/sos_phone.c`, `phone/component.cmake` | the App's descriptor for the Phone's App host, its page, GO's events, `sos_host_t` on the host's requests, the settings it keeps |
| PC renderer | `ports/pc/` | renders every screen to PNG with LVGL, drives the real widgets with synthetic touches and checks the gestures |

## Data flow

```
touch --> LVGL widget --> sos_app (controller) --> sos_player --+--> light on/off --> flash screen
                                  |                              |
                                  +---- sos_host (requests) <----+   power profile, backlight, restore
```

The UI only draws and forwards touches. Every decision (what GO does, what a refused character does, when the signal stops) is made in the controller and tested without any drawing.

## Timing and the flash limit

One unit is 200 ms: dot 1, dash 3, gap inside a character 1, between letters 3, between words 7. SOS is sent as one character `...---...` (no letter gaps inside) with 7 units of dark between repeats. A custom text has 14 units between repeats, so its start can be recognised.

The shortest light-plus-dark pair is two units, which at 200 ms is 400 ms: at most 2.5 flashes per second, never more than 3 in any second. 200 ms is also the hard lower limit of the unit (`SOS_UNIT_MS_MIN`): the player raises a shorter request to 200 ms. The tests check every character, doubled characters and dense texts against the limit.

## The host contract

Described in full at the top of `core/include/sos_host.h`. In short:

1. The App asks for grants (keep the screen awake, set the backlight, suspend background apps, pause Wi-Fi, pause Bluetooth). The host does the work and remembers the previous state.
2. The App asks for the restore on every stop path: tap on GO, App closed, lock, error. The host puts everything back.
3. If the App ends without asking, the host restores by itself. The App never relies on that, the host never relies on the App.
4. A request that only saves power (a pause) may be refused: the signal goes on and the player records that it ran degraded. A refused backlight or keep-awake grant means no signal is possible: nothing starts and everything is given back.

## Power profiles

| Profile | Requests while signalling |
|---|---|
| Normal | nothing paused |
| Saver | background apps suspended, the network stays on |
| Reserve | Wi-Fi, Bluetooth and background apps paused: the device is fully offline while it signals and no message arrives until the signal stops |

The profile applies only while signalling. The backlight level and the keep-awake request are made for every profile.

## Gestures

Holding GO for one second starts the signal. A tap on GO stops it. Only GO stops it: while signalling, the flash screen swallows every other touch. The finger that started the signal does not stop it when it lifts.

## On the SimpleGo Phone

The Phone's App host opens the App's page (480 x 708 above its Dock) and hands it a set of requests (`sg_app_page_host_t`, in the Phone's `sg_app.h`). The adapter maps them onto `sos_host_t`:

| `sos_host_t` | On the Phone |
|---|---|
| keep screen awake | the automatic lock waits and falls due when the signal ends |
| set backlight | the level of the signal; the screen becomes a lamp: white, only GO and the Dock's handles over it |
| pause Wi-Fi | the Wi-Fi off until the signal ends |
| pause Bluetooth | nothing to pause: the Phone's firmware does not use Bluetooth |
| suspend background apps | the living background holds, running App services hear that the screen is held |
| restore | all of it undone, by the App or by the host itself when the page goes |

**The light is the backlight.** A frame on the panel is shown at its next refresh, up to 16.6 ms late, and a full white frame every 200 ms would be drawn each time. The Phone draws the white screen once and switches the backlight at the times the player scheduled (`sos_player_next_edge`, an `esp_timer`): exact and without tearing.

GO's hold belongs to the App while its page is open (`SG_APP_PAGE_GO_HOLD`); a second tap on GO still locks. A lock closes the page at once: the signal stops, the backlight goes off before the lock is drawn, and what was typed is overwritten.

The App keeps the brightness, the power profile, the tab and the custom text, sealed with the profile; Remove deletes them.

## Trust boundaries

- The text field is untrusted input: it is checked as UTF-8, limited to 64 characters, and every character is looked up in the table. Nothing is ever silently dropped.
- The host is trusted to honour the contract, and the App is written so that a failing host (a refused grant, a restore that does not confirm) cannot leave it stuck: it retries the restore, gives up after eight tries and flags it.
- There is no network and no secret in this App. On the Phone it stores the settings named above, and only those.
