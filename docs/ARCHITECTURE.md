# Architecture

SOS Light is a SimpleGo Phone App. It turns the screen into a signal light that flashes SOS or a custom Morse text, needs no network, and can ask the host to save power while it signals.

This repository holds the App core and its screens, built and tested on a PC, and in `phone/` the adapter that makes it an App of the SimpleGo Phone.

## Parts

| Part | Folder | What it does |
|---|---|---|
| Morse encoder | `core/src/sos_morse.c` | ITU-R M.1677-1 table, timing in units, the SOS prosign, custom text checks |
| Signal player | `core/src/sos_player.c` | idle, signalling and stopping states on an injected clock; dark for a moment, then light on and off with timestamps; repeats until stopped |
| App controller | `core/src/sos_app.c` | sections, the text field's input filter, brightness, power profile, GO's hold, the way to the signal and back, the taps and the lock time that end it, every other stop path |
| The lamp on the page | `core/src/sos_film.c` | the film's times, the set strength, the ruler, GO's charge, the flashlight's steady lamp, as numbers from a clock: what the lens and the Morse row show. Also the curves of the movements |
| What is kept | `core/src/sos_saved.c` | the settings as a record, version 2; version 1 is carried over |
| Host interface | `core/include/sos_host.h` | the only way the App changes anything outside itself |
| Texts | `core/src/sos_i18n.c` | English and German |
| Screens | `ui/sos_ui.c`, `sos_panel.c` | LVGL 9: the page with its three sections on one strip, the panels "Power profile" and "How the signal ends", the step that moves everything |
| Lens, Morse row, ruler | `ui/sos_lens.c`, `sos_row.c`, `sos_ruler.c` | the lens blended from five pictures (one set for both lenses of the page); the row mixed from two masks (marks, soft light); the ruler |
| The big movements | `ui/sos_stage.c`, `sos_draw.c` | the page as pictures, put together row by row into the display's buffer |
| Dock mock | `ui/sos_dock_mock.c` | a static copy of the host's Dock (starry sky, GO, chevrons, side handles) so the PC screenshots show a whole screen; built to the Dock reference and measured against it by `tools/check_dock.py`. Not part of the App |
| Phone adapter | `phone/sos_phone.c`, `phone/component.cmake` | the App's descriptor for the Phone's App host, its page, GO's events, `sos_host_t` on the host's requests, the settings it keeps |
| PC renderer | `ports/pc/` | renders every screen to PNG with LVGL, drives the real widgets with synthetic touches and checks the gestures |

## Data flow

```
touch --> LVGL widget --> sos_app (controller) --> sos_player --+--> light on/off --> the host's lamp
                                  |                              |
                                  +---- sos_host (requests) <----+   power profile, backlight, restore
```

The UI only draws and forwards touches. Every decision (what GO does, what a refused character does, when the signal stops) is made in the controller and tested without any drawing.

## Timing and the flash limit

One unit is 200 ms: dot 1, dash 3, gap inside a character 1, between letters 3, between words 7. SOS is sent as one character `...---...` (no letter gaps inside) with 7 units of dark between repeats. A custom text has 14 units between repeats, so its start can be recognised.

The flashlight is a sequence of its own kind (`sos_seq_t.steady`): one light without an end. It goes through the same player and the same requests as a signal, so every way out gives the backlight and what was paused back; it is on at the start, and `sos_player_next_edge` has nothing to tell.

The shortest light-plus-dark pair is two units, which at 200 ms is 400 ms: at most 2.5 flashes per second, never more than 3 in any second. 200 ms is also the hard lower limit of the unit (`SOS_UNIT_MS_MIN`): the player raises a shorter request to 200 ms. The tests check every character, doubled characters and dense texts against the limit.

## The host contract

Described in full at the top of `core/include/sos_host.h`. In short:

1. The App asks for grants (keep the screen awake, set the backlight, suspend background apps, pause Wi-Fi, pause Bluetooth). The host does the work and remembers the previous state.
2. The App asks for the restore on every stop path: the taps, App closed, lock, error. The host puts everything back.
3. If the App ends without asking, the host restores by itself. The App never relies on that, the host never relies on the App.
4. A request that only saves power (a pause) may be refused: the signal goes on and the player records that it ran degraded. A refused backlight or keep-awake grant means no signal is possible: nothing starts and everything is given back.

## Power profiles

| Profile | Requests while signalling |
|---|---|
| Normal | nothing paused |
| Saver | background apps suspended, the network stays on |
| Reserve | Wi-Fi, Bluetooth and background apps paused: the device is fully offline while it signals and no message arrives until the signal stops |

The profile applies only while signalling. The backlight level and the keep-awake request are made for every profile.

## To the signal and back

| Phase | Time | What happens |
|---|---|---|
| the page slides over | 220 ms | only after a tap on "Flashlight" from another section: the slide takes 680 ms, the page parts on the way |
| GO is held | 1000 ms | the lens fills to the set strength, the line fills with gold; let go early, both go back |
| the page parts | 560 ms | head up, everything below the lens and the Dock down, the lens grows into white |
| dark | 400 ms | not before the flashlight. The lamp is on the screen, the backlight off; the player has started and tells its first edge |
| signal | until it ends | white or black, nothing else; the flashlight: white |
| the page comes back | 760 ms | dark at once, then the parts slide back |

GO does nothing in any phase but the first. A touch counts anywhere on the screen, when the finger is set down: two (or three) with at most 450 ms between one and the next end the signal. With a lock time no touch does anything and none is counted until it has passed; it counts from the first flash, for the flashlight from the moment it is white. When it is over it is over for good, also when the clock wraps. The signal never ends by itself, and a restart of the device ends it without starting it again.

## The lamp on the page

The page plays the message once with lens and row together, rests, and plays again. The times are those of the App's first film:

| Step | Time |
|---|---|
| at rest | 1000 ms |
| the row goes dim, the star goes out | 320 ms |
| each element: up in 80 ms, down in the last 80 ms | dot 320 ms, dash 960 ms, 320 ms between two |
| back to rest | 320 ms |
| at rest | 1600 ms |

It plays in the power profile Normal only, and not while a panel or the keyboard is open, a finger moves the page, or the page cannot be seen. 80 % brightness is the film; below it the light sinks to a small golden glow, above it the glass fills up. While the ruler is moved the lamp stands on at the set strength, in every profile, and the row of both sections with it. In Flashlight the lamp always stands on at the set strength, and its row is one light 276 pixels long. The lamp is a picture: the backlight does not change before the signal.

## Movements

Everything that changes on the page moves. The sections lie side by side on one strip: SOS, Flashlight, Custom Morse (their numbers in the record are 0, 2, 1 and never change). A tap slides it (760 ms, to the flashlight 680 ms), a finger too, one section at a time (640 ms after it); a finger that has moved is no tap, neither on a name nor on the lamp. The line "Hold GO to signal" changes to "Hold GO for light" with the section; the panels come up from the Dock's line (760 ms) and go down again (680 ms) while the page behind goes dark; choices have a knob that slides (420 ms). When the whole screen moves, its labels are not drawn again in each frame: the parts are taken as pictures once, and `sos_stage.c` puts each frame together from them. With the host's pixel engine (`sos_tools_t`) a frame is a few jobs, and so is the blend of the lens; without one (on a PC) the same is done row by row. The engine enlarges in steps of 1/16, so the first and the last bit of the lens' growth, where it is slow, is done by the processor. It mixes the rows with the ESP32-P4's vector unit (`phone/sos_pie.S`, the same sums as `sos_px_grow` and `sos_px_mix2c` in C, bit for bit) into strips of fast internal RAM, and the engine takes each strip to the screen while the next one is drawn. That RAM, 46 KB, is there for the length of a movement only; without it the same is done more slowly. The PC scenario runs every movement both ways and compares the pictures.

## On the SimpleGo Phone

The Phone's App host opens the App's page (480 x 708 above its Dock) and hands it a set of requests (`sg_app_page_host_t`, in the Phone's `sg_app.h`). The adapter maps them onto `sos_host_t`:

| `sos_host_t` | On the Phone |
|---|---|
| keep screen awake | the automatic lock waits and falls due when the signal ends |
| set backlight | the level of the signal; the screen becomes a lamp: white and nothing on it (`lamp`, SDK 3), dark until the first flash, or lit at once for the flashlight; every touch of it comes to the App |
| pause Wi-Fi | the Wi-Fi off until the signal ends |
| pause Bluetooth | nothing to pause: the Phone's firmware does not use Bluetooth |
| suspend background apps | the living background holds, running App services hear that the screen is held |
| restore | all of it undone, by the App or by the host itself when the page goes |

**The light is the backlight.** A frame on the panel is shown at its next refresh, up to 16.6 ms late, and a full white frame every 200 ms would be drawn each time. The Phone draws the white screen once and switches the backlight at the times the player scheduled (`sos_player_next_edge`, an `esp_timer`): exact and without tearing.

The adapter needs version 3 of the App SDK; an older Phone's build ends with that message. The host also moves its Dock out of the way (`dock_shift`), draws a frame at each refresh while something moves (`every_frame`), lends its pixel engine (`pixels`) and decodes the lens pictures (`picture`): the Phone has a hardened JPEG decoder already, a second one would only take room. The PC build uses the one inside LVGL.

GO's hold belongs to the App while its page is open (`SG_APP_PAGE_GO_HOLD`); a second tap on GO still locks. During a signal there is no GO. A lock closes the page at once: the signal stops, the backlight goes off before the lock is drawn, and what was typed is overwritten: the text field, the Morse row, and the pictures of the section that movements use.

The App keeps the brightness, the power profile, the section, how the signal ends and the custom text, sealed with the profile; Remove deletes them. A record it cannot read stays where it is until the user changes something.

## Trust boundaries

- The text field is untrusted input: it is checked as UTF-8, limited to 64 characters, and every character is looked up in the table. Nothing is ever silently dropped.
- The host is trusted to honour the contract, and the App is written so that a failing host (a refused grant, a restore that does not confirm) cannot leave it stuck: it retries the restore, gives up after eight tries and flags it.
- There is no network and no secret in this App. On the Phone it stores the settings named above, and only those.
