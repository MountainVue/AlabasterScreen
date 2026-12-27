# AlabasterScreen architecture

AlabasterScreen puts a Klipper printer's state on a screen next to the printer:
anything from a 2.9" e-paper panel driven by a microcontroller to a 7" colour
touchscreen on the printer's own Raspberry Pi. It is the companion to
[Alabaster](https://github.com/MountainVue/Alabaster), the web interface, and it
installs and behaves like KlipperScreen wherever the hardware allows.

## One program, two kinds of hardware

A screen is attached in one of two ways, and they cannot share a runtime:

- **To a Linux host** (HDMI, DSI or SPI panels on a Pi). This is
  KlipperScreen's world: a service on the host, installed by a script, updated
  by Moonraker.
- **To a microcontroller** (a Pico 2 W behind an e-paper panel). There is no
  operating system to install into. The firmware is flashed, and the board
  reaches Moonraker over Wi-Fi.

A Pico cannot drive a 7" panel (an 800×480 colour frame is larger than its
RAM), and a Pi is wasted on a 296×128 e-paper strip, so both are first-class.
The Linux application and simulator share the C++ core and LVGL profiles. The
Pico 2 W uses a deliberately smaller MicroPython implementation: at this fixed
resolution, direct framebuffer drawing is easier to install and maintain than
a cross-compiled LVGL firmware. Its screens have their own design, two roles
called Glance and Console, described in
[targets/pico_micropython/README.md](../targets/pico_micropython/README.md);
the simulator's 296×128 profile does not specify them.

```text
targets/linux                     targets/simulator
   │ DRM/fbdev, evdev                │ PNG files, fixtures
   │ WebSocket (POSIX)               │
   └──────────────┬──────────────────┘
                  ▼
          ui/ profiles on LVGL
                  │
                  ▼
          core/ Moonraker session and printer state

targets/pico_micropython
   │ SPI panel, I²C touch, keys, Wi-Fi WebSocket, NTP
   └── Glance and Console screens over per-domain printer state
```

## core

`core/` knows Moonraker and nothing else. It never opens a socket: each C++
target implements `Transport` (a text-frame WebSocket that reconnects on its
own and reports every transition), so the host session can be tested against a
fake. The MicroPython target mirrors the field-scoped subscription, printer
state calculations and no-command-replay rule in a smaller device-specific
implementation, covered by host-side Python tests.

- **`Session`** identifies as a `display` client, waits for Klipper, then
  subscribes to a field-scoped selection (`subscription.cpp`). Field scoping is
  measured, not taste: subscribing to whole objects costs about four times the
  notification traffic, almost all of it a Kalico extruder's `control_stats`.
- **Everything on screen comes from that one subscription.** Nothing is read
  once and left to go stale. The values it does not carry are fetched again
  when they can have changed: a file's slicer metadata with the subscribed
  filename, and the printer's list of sensors, its heater limits, the
  temperature graph and the last job each time Klipper becomes ready. After
  that the graph grows from the subscribed readings, and Moonraker reports each
  new job.
- **A dropped connection keeps the last-known state.** `Availability` says
  whether it is current, in the same vocabulary as Alabaster's availability
  store, so both describe a restart the same way.
- **Commands are never replayed.** A request outstanding when the socket drops
  is answered with an error, and the user taps again.
- **`notify_proc_stat_update` is discarded before parsing.** Moonraker pushes
  it to every socket once a second and it cannot be declined; on a
  microcontroller, parsing a kilobyte of host CPU statistics per second is the
  largest single cost of staying connected.
- **Remaining time** is Alabaster's Print card estimate, ported: the slicer's
  estimate, else extrapolation from file position, else from filament, with the
  same 60-second floor. The two products must show the same figure.

## Strings

Translations live in one place: Alabaster's `src/locales/*.json`.
`tools/gen_strings.py` reads them at the tag pinned in `tools/strings.json` and
generates `text_ids.hpp` and `text_tables.cpp`, which are committed so a build
never needs the network. A string Alabaster has no key for is defined under
`local` in the same file, with every language. Bumping the tag and rerunning the
script is how AlabasterScreen picks up new translations.

## Profiles

A C++ profile is one layout for one class of display: a size class and a colour
depth. It owns the widgets on the screen it is given, redraws them from a
`ScreenView`, and reports taps as `Action`s. It never talks to Moonraker.

**Selection.** `screen: auto` in the config asks every profile how well it fits
the display (`fit()`), and the best one wins. Any other value names a profile
and wins even when it does not fit, so detection can always be overridden. An
unknown name is an error, never a silent fallback, because a typo that quietly
shows another layout looks like a bug in the layout.

**Detection.** A Linux target reads resolution and colour depth from the
display it opens. E-paper panels cannot be identified over SPI, so a
microcontroller build knows its panel at compile time and the config names it.

**Design.** A profile is drawn from an approved mockup, and the mockup is the
specification. The e-paper profile copies its coordinates from the mockup's
drawing routines; changing the layout means changing the mockup first. Colour
profiles are designed from Alabaster's dark theme and its semantic tokens, so
on a large screen AlabasterScreen looks like Alabaster. The e-paper profile is
its 1-bit counterpart and borrows only the structure.

| Profile | Display | Status |
| --- | --- | --- |
| `epaper-strip` | small landscape e-paper, 200–420 × 96–180 (2.13" 250×122 and 212×104, 2.66" 296×152, 2.9" 296×128) | drawn, simulated |
| square and large e-paper | 200×200, 400×300, 800×480 1-bit | to be designed |
| `touch-landscape` | landscape colour touchscreen, 800×480 and up | [mockup](design/touch-landscape.html) approved; frame, Home and Heat drawn and simulated |

**Resolution is a range, not a list.** A profile covers a class of displays
and sizes its layout at run time, so a panel nobody has tested yet works if it
falls inside the class. `epaper-strip` is drawn at 296×128 in its mockup and
reproduces that mockup exactly at that size; every other size follows rules
written on its `Layout`: the header and 12 px text never scale, the action
column is never narrower than the longest word on its buttons in the current
language, rows spread over the height that is left, and what does not fit
gives way in a fixed order. A figure is never truncated: a reading steps down
a font size, a reached target temperature is dropped, and a button loses its
icon before its label. The simulator renders every fixture at any size
(`--size 250x122`), which is how a new panel is checked before it is bought.

### What the touch profile has to respect

A touchscreen redraws while a finger is on it. `touch-landscape` therefore
keeps its widgets between frames and changes only what differs; rebuilding them
would delete the button being pressed and lose the tap. A button that changes
meaning under the finger is replaced, so the tap does nothing.

`navigate()` in the UI library decides what a tap does to the page, the dialog
and the keypad, and whether it is also a command. A target runs that and sends
the commands, so every target behaves the same. Emergency stop, cancel and
starting a print always ask first. While the readings are not current, every
control that commands the printer is disabled. Controls whose page is not built
yet are drawn disabled.

On a larger screen, text and controls keep their size and the cards grow.

### What the e-paper profile has to respect

The panel's four grey levels need a waveform that drives every pixel through
black and white first, so state is carried by shape and contrast and never by
a grey tone. The one grey image is the Pico's decorative idle screen, which
carries no state. It reaches the greys without flashing: the partial clearing
below does the black-and-white stage, and Waveshare's Gray4 table runs with
its own blinking stage zeroed.
The Pico target draws in strict black and white and changes the screen in
place with a partial refresh, whose waveform drives changed pixels long enough
to leave no trace of the previous image. Its first image is a boot screen,
drawn before the rest of the firmware loads, which the first screen of
printer data replaces in place. The Pico never uses the controller's 1-bit
full refresh, which blinks the panel several times. Where it needs a clean
slate it clears instead: every pixel is driven black, then white, then to the
image, each with the partial waveform. It clears for the boot screen, when
Glance's inverted error screen or its offline screen comes or goes, after the
grey idle image, and as a cleanup after 20 partial refreshes or 30 minutes
while nobody is touching the panel. Events refresh at once; readings are rendered at most once a minute in
Glance and every ten seconds in an active Console, and a frame that has not
changed is never sent.

## Configuration

`AlabasterScreen.conf` has KlipperScreen.conf's shape: `[main]`,
`[printer <name>]` sections with `moonraker_host`, `moonraker_port` and
`moonraker_api_key`, plus `[preset <name>]` sections with `extruder` and
`heater_bed`. A preset missing a temperature leaves that heater alone; a file
with no presets gets Alabaster's own (PLA, PETG, ABS).

On a Linux host the file lives in `printer_data/config`, where KlipperScreen's
does, so it can be edited from Alabaster's Configuration page. The experimental
MicroPython target currently keeps Wi-Fi, Moonraker address, role, time zone,
rotation, light and presets in an untracked `device_config.py` on the Pico. Moving
non-secret display configuration to Moonraker's `config` root remains a later
provisioning improvement.

## Installation and updates

**Linux.** An install script sets up a systemd service named `AlabasterScreen`,
adds it to `moonraker.asvc` so Moonraker may restart it, writes a default
config, and adds an `update_manager` entry. Releases are prebuilt for arm64
and armhf: the host never compiles. Moonraker's `type: zip` supports both
`managed_services` and `system_dependencies`, so the install script writes the
entry with the asset name for the host's architecture.

**Microcontroller.** Install current official Pico 2 W MicroPython once, then
copy `main.py`, `device_config.py` and the `alabaster_screen` package through
Thonny. A packaged upload tool and over-Wi-Fi update mechanism remain future
work; the repository never contains the user's real credentials.

## Development

Everything builds on the host in a container, so a Windows or macOS
workstation builds what CI and a Pi do:

```bash
docker build -t alabaster-screen-dev -f tools/dev.Dockerfile tools
docker run --rm -v "$PWD":/src -v alabaster-screen-build:/build alabaster-screen-dev \
  sh -c "cmake -S /src -B /build -G Ninja && cmake --build /build && /build/alabaster_screen_tests"
```

The simulator renders a profile to PNG from fixture files, one per state, with
no hardware and no printer:

```bash
/build/alabaster-screen-sim --lang nb --scale 3 --out out fixtures/*.json
/build/alabaster-screen-sim --size 800x480 --depth color --scale 1 --out out fixtures/touch/*.json
```

Dependencies are fetched by CMake at pinned tags: LVGL (drawing, on every
host target), ArduinoJson (host core) and doctest (tests only). Fonts are Source
Code Pro, Alabaster's default face, converted by `tools/gen_fonts.sh` to 1-bit bitmaps for e-paper and
antialiased ones for colour screens. The touch profile's icons are Alabaster's,
converted by `tools/gen_touch_icons.mjs`; the Pico gets the same face as MicroPython modules from
`tools/gen_pico_fonts.py` for 14 px and up, and uses MicroPython's built-in
8×8 font below that, where Source Code Pro breaks up in one bit per pixel. The MicroPython target has no third-party runtime
dependencies. Its host-side tests run in CTest when Python is available, and
`tools/render_pico_screens.py` renders every Pico screen to PNG from the same
code.

## Order of work

1. Core, tests, simulator and the e-paper profile. **Done.**
2. Experimental Pico 2 W MicroPython target: panel, touch, refresh scheduler,
   Wi-Fi, Moonraker transport and commands. **Implemented; device validation
   pending.**
3. The colour touch profile. The mockup is approved, and the frame, Home and
   Heat are built. **Next:** Move, Filament, Files, More and Tune.
4. The Linux target, its WebSocket transport, and installation like
   KlipperScreen.
5. Pico packaging, configuration from Moonraker and over-Wi-Fi updates after
   the device behavior has been validated.
