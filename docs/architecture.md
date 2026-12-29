# AlabasterScreen architecture

AlabasterScreen puts a Klipper printer's state and controls on a touchscreen
connected to the printer's own Linux host. It is the companion to
[Alabaster](https://github.com/MountainVue/Alabaster), the web interface, and it
installs and updates like KlipperScreen.

```text
targets/linux                     targets/simulator
   │ framebuffer, touch panel        │ PNG files, fixtures
   │ WebSocket and HTTP              │
   └──────────────┬──────────────────┘
                  ▼
          ui/ profiles on LVGL
                  │
                  ▼
          core/ Moonraker session and printer state
```

## core

`core/` knows Moonraker and nothing else. It never opens a socket: each
target implements `Transport` (a text-frame WebSocket that reconnects on its
own and reports every transition), so the session can be tested against a fake.

- **`Session`** identifies as a `display` client, waits for Klipper, then
  subscribes to a field-scoped selection (`subscription.cpp`). Field scoping is
  measured, not taste: subscribing to whole objects costs about four times the
  notification traffic, almost all of it a Kalico extruder's `control_stats`.
- **Everything on screen comes from that one subscription.** Nothing is read
  once and left to go stale. The values it does not carry are fetched again
  when they can have changed: a file's slicer metadata with the subscribed
  filename, when a print starts and when the file is replaced, and the printer's list of sensors, its heater limits, the
  temperature graph and the last job each time Klipper becomes ready. After
  that the graph grows from the subscribed readings, and Moonraker reports each
  new job.
- **A dropped connection keeps the last-known state.** `Availability` says
  whether it is current, in the same vocabulary as Alabaster's availability
  store, so both describe a restart the same way.
- **Commands are never replayed.** A request outstanding when the socket drops
  is answered with an error, and the user taps again.
- **`notify_proc_stat_update` is discarded before parsing.** Moonraker pushes
  it to every socket once a second and it cannot be declined.
- **Remaining time** is Alabaster's Print card estimate, ported: the slicer's
  estimate, else extrapolation from file position, else from filament, with the
  same 60-second floor. The two products must show the same figure.

## Strings

English and Norwegian come from Alabaster's `src/locales/*.json`.
`tools/gen_strings.py` reads them at the tag pinned in `tools/strings.json` and
generates `text_ids.hpp` and `text_tables.cpp`, which are committed so a build
never needs the network. A string Alabaster has no key for is defined under
`local` in the same file, in both languages. Bumping the tag and rerunning the
script is how AlabasterScreen picks up new texts.

The other 21 languages have all their strings in `tools/translations/<code>.json`.
The script shows English for a string missing there and names it, and refuses one
whose placeholders differ from the English. After changing Chinese, Japanese or
Korean, run `tools/gen_noto_fonts.py` too.

Lines in Arabic and Hebrew are drawn from right to left (`script.cpp` in `core/`),
but the layout is the same in every language: the side bar stays on the left.

## Profiles

A profile is one layout for one class of display. It owns the widgets on the screen it is given, redraws them from a
`ScreenView`, and reports taps as `Action`s. It never talks to Moonraker.

**Selection.** `screen: auto` in the config asks every profile how well it fits
the display (`fit()`), and the best one wins. Any other value names a profile
and wins even when it does not fit, so detection can always be overridden. An
unknown name is an error, never a silent fallback, because a typo that quietly
shows another layout looks like a bug in the layout.

**Detection.** The Linux target reads the resolution from the framebuffer and
uses the first screen a profile fits.

**Design.** A profile is drawn from an approved mockup, and the mockup is the
specification; changing the layout means changing the mockup first. Profiles
are designed from Alabaster's dark theme and its semantic tokens, so
AlabasterScreen looks like Alabaster.

| Profile | Display | Status |
| --- | --- | --- |
| `touch-landscape` | landscape touchscreen, 800×480 and up | [mockup](design/touch-landscape.html) shows every page as built |

**Resolution is a range, not a list.** A profile covers a class of displays
and sizes its layout at run time, so a panel nobody has tested yet works if it
falls inside the class. `touch-landscape` lays its pages out in units: a screen
has at least 800×480 of them, and `Scale` turns them into pixels with one
factor. Screens of the same proportions therefore show exactly the same page at
another size, and other proportions give their extra room to the cards. Only
`Painter` knows about pixels, apart from pictures, which are prepared at the size
they are shown. Text wraps and is shortened by its width in units, so that does
not depend on the screen either, and letters and icons are drawn at their final
size rather than enlarged. The simulator renders every fixture at any size
(`--size 1024x600`), which is how a new panel is checked before it is bought.

### What the touch profile has to respect

A touchscreen redraws while a finger is on it. `touch-landscape` therefore
keeps its widgets between frames and changes only what differs; rebuilding them
would delete the button being pressed and lose the tap. A button that changes
meaning under the finger is replaced, so the tap does nothing.

A tap counts only when the finger lands and lifts on the same element. Dragging
off a button, or onto one, does nothing.

`navigate()` in the UI library decides what a tap does to the page, the dialog
and the keypad, and whether it is also a command. A target runs that and sends
the commands, so every target behaves the same. Emergency stop, cancel,
printing again, deleting a file, measuring vibrations and running a macro always
ask first. A file's own page is the question before printing it. While the
readings are not current, every control that commands the printer is disabled.

What is safe is decided in `core/` and checked twice, when a control is drawn
and when its command is sent:

- Nothing moves or extrudes from the screen while printing. Homing, motors off
  and changing the mesh also wait while a print is paused.
- An axis moves only when homed, within its travel, and Z not below 0.
- Calibrating the mesh, the Z offset, the bed screws and the input shaper needs
  all three axes homed. The screen never homes on its own: until they are, the
  button that starts one is disabled and Home all stands next to it.
- Extruding needs the printer's `min_extrude_temp`, or 170° where that is 0.
- No heater is turned off from the screen while printing. Pause first.
- During a print, also a paused one, a change of a target by more than 30°, or
  one that leaves the hotend too cold to extrude, asks first. Settings can turn
  the question off, but not the rule above.
- While the nozzle is calibrated against a sheet of paper nothing else moves the
  printer, one step is sent at a time, and below 1 mm a step down is at most
  0.1 mm.
- Nothing else moves the printer either during a round of the bed screws,
  whichever client started it, or while this screen measures the bed at the
  screws or vibrations. A paused print cannot resume meanwhile.

G-code from the screen uses the names of Klipper's own commands. Where a macro
has replaced one with `rename_existing`, the macro runs, as it does from any other
client. That includes pause, resume and cancel, which go through Moonraker. The
only macros the screen names itself are the ones the user runs from Macros, and
Load and Unload on Filament. Load runs `LOAD_FILAMENT` or `FILAMENT_LOAD`, Unload
`UNLOAD_FILAMENT` or `FILAMENT_UNLOAD`, and a button without a macro is hidden.
Klipper cannot say whether a macro needs homing, so none of these wait for it.

Home and Heat have room for three presets. With more, the third button opens a
list of the rest.

Speed, flow, fans and Z offset can be pressed faster than Klipper answers. The
controller adds the presses up, keeps one command on its way, and sends only the
latest value after it.

The bed mesh is shown flat or in 3D, one saved choice for its page, the whole
screen it opens over when tapped, and Settings. The 3D view
is a still picture from Alabaster's right front angle, of the mesh Klipper
interpolates. `draw_mesh` renders it on the CPU with a depth buffer, once per
mesh, so it needs no GPU. The emergency stop stays in its corner, and without a
connection the page falls back to the ordinary one, whose header says so.

Home without a print shows one of three views, chosen in Settings:

- Ready check, the default, says whether the spool, the bed mesh and the filament
  sensor are ready. A line turns orange without a spool or with less than 50 g
  on it, without a loaded mesh, or when a sensor sees no filament, also one that
  is turned off with `SET_FILAMENT_SENSOR`. It has only the lines the printer
  has: the spool needs Spoolman.
- Quick controls has up to eight buttons. `quick_controls()` in `core/` lists
  what this printer can have, and Settings chooses among them. They send the
  same commands as the other pages, under the same rules.
- Recent files offers the three newest files, from `server.files.list`, which
  covers every folder and is read again when Moonraker says the files have
  changed.

Back leads to the page the user came from, wherever that was, and a page of the
side bar starts over. The keypad for a temperature opens over the page it was
asked for on, and both Back and Set return there.

When a print has finished, failed or been cancelled, its result takes the place
of those files until it is closed or another print starts. The id of the job
closed last is kept in Moonraker's database, under `alabaster_screen`, so a
closed result stays closed after a restart and an unseen one is shown again.

The clock is a page that opens by itself, after the minutes set in Settings
without a touch anywhere on the screen, and only when nothing goes on: no print
or pause, no paper test, bed screws or measurement, no update, and a connection
that is current. A print started by any client, a shutdown or a lost connection
closes it at once. A touch closes it and does nothing else, except on the
emergency stop, which asks as always. A print leads to Home. Everything else
leads back to the page the clock covered, with its scrolling and what was being
typed, but without a question nobody answered.

Mesh is in the side bar only when the printer has a bed mesh. Files and Camera
are under More, Files also behind All files on Home, and Camera is dimmed until
Moonraker lists an enabled camera. The camera's snapshot is fetched once
a second, and only while its page is open, because decoding it takes time from
the computer that runs Klipper. When a snapshot fails the page says so instead of
keeping the last one, which would pass for what the camera sees now. A path in
the snapshot URL belongs to the printer's web server on port 80, not to
Moonraker, whose API key is never sent to a camera.

A tap on the graph on Heat opens it over the whole screen, with the readings of
its lines above it. Like the mesh, it keeps the emergency stop and falls back to
its ordinary page without a connection.

Updates asks Moonraker to check one source at a time. Moonraker answers a full
check only when its slowest source is done, and starts no other check meanwhile.
On its own, each of MountainVue's sources, known by the owner of its repository,
is checked when the page opens, at most every five minutes, and goes ahead of
the others that wait. The others are checked on request, the system packages
last. A check already under way cannot be interrupted. An update may restart
Klipper, so it is refused during a print, a pause or a calibration, and nothing
that moves the printer starts until it is done, whichever client started it.

This screen looks for a new version of itself, and only itself, as seldom as
Settings says and never more than once a day. When it last did is kept in
Moonraker's database, under `alabaster_screen`, so a restart does not make it
look again. What Moonraker already knows is read at every connection, which asks
nobody else. A print makes the check wait, and one that fails is tried again the
next day. A new version is a line under Notices and an icon beside the time, also
on the clock, both leading to Updates. Installing without a question is off by
default. It needs a known new version, checks that are on, and the chosen minutes without a
touch, a job, a calibration, a command under way or a heater on
(`can_install_unattended`). A failed attempt is repeated after a day.

System reads the computer's state with `machine.proc_stats` every two seconds,
and only while it is open; `notify_proc_stat_update` stays discarded. Every
restart asks first. All but restarting this screen wait for a print, a pause, a
calibration or a move to end, and none starts while an update is being installed.

**Console** shows Moonraker's `server.gcode_store`, then follows
`notify_gcode_response`. Temperature reports are left out. The log stays at its
newest line until it is scrolled up. Tapping a sent command puts it in the input
line and does not send it. A typed command goes out as typed, so the rules in
`core/` cannot judge what it moves; sending therefore waits for a print, a pause,
a calibration or an update to end, and reading does not.

**Power** lists Moonraker's `machine.device_power.devices` and follows
`notify_power_changed`. Moonraker does not say what a device feeds, so turning one
off always asks, and the question says when a print is running or a heater is on.
Turning on does not ask. A device with `locked_while_printing` is locked during a
print. Klipper reports a fault while its boards have no power, so the fault page
has a button for Power, which opens over a fault. Without devices, the tile under
More is dimmed.

**Network** is about the computer the screen is connected to, not Moonraker's, so
it also opens while Moonraker cannot be reached. The address needs nothing
installed. Choosing a Wi-Fi network needs NetworkManager and permission to use it,
which `install.sh` grants; without NetworkManager the page shows only the
address. Networks that need a user name are listed but cannot be chosen. A password
is shown while it is typed, handed to NetworkManager, and never logged or written
to `.AlabasterScreen.conf`. `targets/linux/network.cpp` runs `nmcli` on another
thread and hands it the password on standard input, since anyone on the computer
can read a program's arguments.

**Bed screws** offers what the printer has: `[screws_tilt_adjust]` measures with
the probe, `[bed_screws]` goes from screw to screw with a sheet of paper. With
both, the page measures and has a button for paper; with neither, the tile is
dimmed. Both need homed axes, and wait for a print or a pause to end. A
screw within 6 minutes of a turn is shown as level, the limit Klipper's manual
gives. While the paper round is active nothing else may move the printer, as in
the paper test. Klipper reports it in `bed_screws`, not `manual_probe`, and
answers its commands before the nozzle has arrived, so each is followed by
`M400`. `ABORT` leaves the nozzle on the bed, so Cancel lifts it afterwards.

**Input shaper** measures with `SHAPER_CALIBRATE` when there is a
`[resonance_tester]`, and sets an axis by hand with `SET_INPUT_SHAPER`. Klipper
has no status object for the shaper: the page asks with a bare
`SET_INPUT_SHAPER`, and reads progress and results from the console's lines.
Measuring needs homed axes and always asks, because only the emergency
stop ends it early. Its result is in use at once and kept by `SAVE_CONFIG`; one
set by hand lasts until Klipper restarts. Everything on the page waits for a
print, a pause or a calibration to end. The tile is dimmed on a printer with
neither section.

**Limits** changes velocity, acceleration, square corner velocity and minimum
cruise ratio with `SET_VELOCITY_LIMIT`, also during a print, one command on its
way at a time like Tune. The first three cannot be raised above `printer.cfg`
from the screen. A value a macro or the print has raised further is shown as it
is and can only be lowered. Reset returns to `printer.cfg`, as a restart does.

**Notices** gathers Klipper's `configfile.warnings`, Moonraker's `warnings` and
`failed_components` from `server.info`, a new version of this screen, and
Moonraker's announcements. Its tile
shows how many there are. A warning goes away with its cause; an announcement
can be dismissed, which Moonraker remembers for every client.

**History** lists Moonraker's jobs, 50 at a time with Show more below them, and
the totals above. It is read again when Moonraker says it has changed, and only
while it is open. The job being printed is left out. Every outcome but
completed and cancelled is shown as failed. Print again asks first, waits like
any other start, and is disabled when Moonraker says the file no longer exists,
which it also does when the file has changed. Removing a job asks first and
keeps the file and the totals.

On a larger screen, text and controls keep their size, and the cards and the
picture of the print grow.

## The Linux target

One thread runs everything: the socket, the session, LVGL and the touch panel.
Only name lookups, thumbnail downloads, fetching and decoding the camera's
picture, and NetworkManager happen on other threads.

- **Screen.** It draws to the kernel's framebuffer, which HDMI, DSI and SPI
  panels all offer, so it needs neither a desktop nor a GPU library. The service
  owns virtual terminal 8 and switches it to graphics mode, which keeps the
  text console from drawing over it.
- **Touch.** It reads the first touch panel it finds in `/dev/input` and looks
  again if the panel goes away.
- **`Controller`** joins the session, the navigation and the profile. It clears
  a question that no longer applies, so a cancel dialog left open cannot turn up
  over the next print, and it shows Klipper's reason when a command is refused.
- **`--screenshot`** runs the same program without a screen and saves what it
  would show. The end-to-end tests use it against a fake Moonraker.

## Configuration

`.AlabasterScreen.conf` has KlipperScreen.conf's shape: `[main]`,
`[printer <name>]` sections with `moonraker_host`, `moonraker_port` and
`moonraker_api_key`, plus `[preset <name>]` sections with `extruder` and
`heater_bed`, and `[graph]` for the graph on Heat. A preset missing a temperature leaves that heater alone; a file
with no presets gets Alabaster's own (PLA, PETG, ABS).

The Settings page changes single lines of this file, or adds or removes a
preset's section, and leaves the rest, comments included, as it was. The last
preset cannot be deleted, because a file without any gets the default ones. It saves first and applies the change after, and
replaces the file in one step, so a power cut cannot leave half of one. It waits
until the file and its folder are on disk, so what the screen shows as saved
survives a power cut too. Turning
the picture is limited to 180°, because a quarter turn may leave no layout that
fits, and so no way back.

The file lives in `printer_data/config`, where KlipperScreen's does, so it can
be edited from Alabaster's Configuration page, and an update, which only
replaces the checkout, leaves it alone. The dot in its name hides it there until
hidden files are shown. It used to be visible, and services installed then still
name the old file, so `scripts/launch.sh` renames it and passes on the new name.

## Installation and updates

`scripts/install.sh` compiles the program, installs a systemd service named
`AlabasterScreen`, adds it to `moonraker.asvc` so Moonraker may restart it,
writes a default config and adds an `[update_manager AlabasterScreen]` section
to `moonraker.conf`. KlipperScreen needs the same screen, so the script asks
before turning it off, and it never uninstalls it. Where NetworkManager runs, it
also adds a polkit rule that lets the user choose the Wi-Fi network.

The update section is `type: git_repo`. Moonraker pulls the source, installs
the packages in `scripts/system-dependencies.json` and restarts the service. It
has no step for compiling, so `scripts/launch.sh`, which the service runs,
compiles when the checkout is not the revision it last built. Meanwhile the
previous version shows the percentage and the compiler's output
(`--build-log`); without a usable one the output goes to the screen as plain
text. The build runs at the
lowest priority and leaves the previous version in place when it fails. The
installer refuses to run during a print, and Moonraker refuses to update then.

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
/build/alabaster-screen-sim --size 800x480 --lang nb --out out fixtures/*.json
```

Dependencies are fetched by CMake at pinned tags: LVGL (drawing), ArduinoJson
(core) and doctest (tests only). Text is drawn with the stb_truetype that comes
with LVGL. Fonts are Source Code Pro, Alabaster's default
face, embedded as outlines by `tools/gen_fonts.mjs`, and the icons are Alabaster's,
converted by `tools/gen_touch_icons.mjs`. Hebrew, Arabic, Chinese, Japanese and
Korean are Noto Sans, embedded by `tools/gen_noto_fonts.py`. Chinese, Japanese and
Korean have only the characters that the translations use, to keep the program
small, so others, in a file's name for example, are drawn as empty boxes.

## Order of work

1. Core, simulator, and the touch profile's frame, Home and Heat. **Done.**
2. The Linux target and its installation. **Done.**
3. The remaining pages: Move, Filament, Files, Camera, Tune, Outputs, Macros, Bed
   mesh, Z offset, Updates, System, Power, Console, Network and Settings. **Done; to be validated on a real printer.**
4. Bed screws, Input shaper, Limits, Notices and History. **Done; to be validated on a real printer.**
