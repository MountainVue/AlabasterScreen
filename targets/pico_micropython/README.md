# Pico 2 W MicroPython target

Experimental AlabasterScreen firmware for this exact combination:

- Raspberry Pi Pico 2 W
- Waveshare Pico-CapTouch-ePaper-2.9, 296×128 black/white
- Current official Raspberry Pi MicroPython firmware
- Moonraker reachable over the same local network on plain `ws://`

It uses only modules included with MicroPython; no package installation is
required. Display SPI, touch I²C, the board's keys, Wi-Fi, NTP, Moonraker
JSON-RPC and the UI all run on the Pico.

## Two roles

Set `ROLE` in `device_config.py` to match how the panel is used.

**Glance** (`"glance"`, the default) is for a printer that already has a main
interface, such as Alabaster on a computer or tablet. The panel answers "when
is it done, and is anything wrong" from across the room, with nothing to
operate. The printer's state picks what it shows:

- **Printing**: the finish time in large type, progress, time left and four
  small readings.
- **Heating**: both heaters against their targets, and the time until they
  are hot.
- **Paused**: a black band with the reason, when the pause gives one, and how
  long the print has waited.
- **Done**: the result stays on screen until the next print. The bottom line
  follows the bed down to the temperature where the part releases, then turns
  black to say the part is ready to remove.
- **Ready**: the loaded spool and the last job's result.
- **Error**: the whole screen inverts, with Klipper's message and the time.
- **Offline**: after 30 seconds without contact, last-known data moves into a
  dotted frame with the time the printer was last heard from.

Swipe sideways, or press either of the first two keys, for a Details page with
every reading; it closes on its own after a minute.

**Console** (`"console"`) is for a printer whose only interface is this panel.
A rail on the left holds four pages; tap it, swipe sideways or use the first
two keys:

- **Now**: the job with Pause or Resume and Cancel, or, when idle, Reprint
  and Preheat for the loaded spool's material.
- **Heat**: both heaters with their power, and preset buttons. The preset that
  matches the current targets is filled.
- **Jobs**: recent prints with their outcome; swipe up or down to scroll, tap
  one to print it again. The queue count starts Moonraker's job queue.
- **Machine**: light, part fan, motors off, home, firmware restart, and the
  host's temperature and load.

A button you press inverts and then turns back, so you can see the tap
landed before its result shows; the rail's tabs simply open their page.
Cancel, reprint, starting the queue and firmware restart ask first. Confirm
on the screen or with the third key. When a command fails, a black band says
so for ten seconds; nothing is retried on its own.

The interface is English only.

## Idle screen

In either role, the third key shows a picture in the panel's four grey
levels: a space scene, or the logo of a printer or Klipper project, chosen
with `IDLE_IMAGE`. The panel turns black, then white, then shows the picture,
without flashing. A touch, any key, or something happening on the printer,
such as a print starting, an error or a lost connection, brings back the
normal screen the same way. In the
Console's confirm dialog, the third key still confirms.

## Starting up

After power-on or a reset, the panel shows the Alabaster mark and name with
the firmware version and one line on what the Pico is doing:

- **Joining Wi-Fi**, or **Restarted after error** when the Pico restarted
  itself after a crash.
- **Finding the printer** while it connects to Moonraker.
- **Waiting for Klipper** once Moonraker has answered.

The boot screen stays for at least three seconds, and until the printer's
state has arrived, then the printer's screen replaces it without the panel
flashing. If Wi-Fi or Moonraker fails, Klipper reports an error, or Klipper
is still starting after 30 seconds, the screen that explains it takes over
instead. Touch and keys do nothing while the boot screen shows.

## Install

1. Keep the current official Pico 2 W MicroPython firmware. The old `.uf2`
   bundled in Waveshare's example is for the original Pico and is not needed.
2. In Thonny, stop any running program and open **View → Files**.
3. Upload the entire `alabaster_screen` directory, including its `fonts`
   folder, to the Pico's root.
4. Upload `main.py` to the Pico's root.
5. Copy `device_config.example.py` to your computer as `device_config.py`,
   fill in the values, and upload that file to the Pico's root.
6. Run `main.py` once from Thonny. After it works, reboot the Pico; a root
   `main.py` starts automatically.

The Pico filesystem should look like this:

```text
/
├── main.py
├── device_config.py
└── alabaster_screen/
    ├── __init__.py   app.py      boot.py     canvas.py   clock.py
    ├── console.py    derive.py   epaper.py   glance.py   icons.py
    ├── keys.py       moonraker.py            settings.py splash.py
    ├── start.py      state.py    touch.py    websocket.py
    ├── widgets.py
    ├── fonts/
    │   └── __init__.py and scp_*.py
    └── idle/
        └── __init__.py and one .bin per picture
```

MicroPython compiles the modules and fonts as it loads them, which takes a few
seconds; the boot screen is drawn first, so this happens behind it.
Precompiling them with `mpy-cross` makes starts faster but is not required.

Re-upload `main.py` when you update from a version without the boot screen:
it now starts `alabaster_screen.start`.

Do not upload the Waveshare test script as `main.py`; AlabasterScreen includes
its own display and touch drivers.

## Configure

`device_config.py` holds the settings below; only the first four are
required. The real file is ignored by Git and must never be committed.

| Setting | Default | Meaning |
|---|---|---|
| `WIFI_SSID`, `WIFI_PASSWORD` | | The network the Pico joins |
| `MOONRAKER_HOST`, `MOONRAKER_PORT` | | The printer's Moonraker; an IP address is also valid |
| `MOONRAKER_API_KEY` | `""` | Leave empty when Moonraker's `trusted_clients` allows the Pico |
| `ROLE` | `"glance"` | `"glance"` or `"console"` |
| `PRINTER_NAME` | the host name | Shown in the corner |
| `TIMEZONE` | `"CET-1CEST,M3.5.0,M10.5.0/3"` | A POSIX time-zone rule, which includes daylight saving. The default is Norway and most of Europe |
| `NTP_HOST` | `"pool.ntp.org"` | On a network without internet access, use the router or the printer's Raspberry Pi |
| `ROTATION` | `0` | `0` or `180`; turns the image and touch together |
| `LIGHT` | `""` | The Klipper object the light tile toggles, such as `"output_pin caselight"` or `"led chamber"` |
| `RELEASE_TEMPERATURE` | `35` | Bed temperature in °C below which a finished part is ready to remove |
| `PRESETS` | PLA, PETG, ABS | Up to three `(name, extruder, bed)` entries |
| `IDLE_IMAGE` | `"space"` | The idle screen's picture: `"space"`, `"bigtreetech"`, `"flashforge"`, `"fluidd"`, `"klipper"`, `"ldo"`, `"mainsail"`, `"mellow"`, `"prusa"`, `"qidi"`, `"ratrig"`, `"voron"` or `"vzbot"` |

Common time-zone rules: `"GMT0BST,M3.5.0/1,M10.5.0"` (UK),
`"EST5EDT,M3.2.0,M11.1.0"` (US Eastern), `"PST8PDT,M3.2.0,M11.1.0"`
(US Pacific), `"AEST-10AEDT,M10.1.0,M4.1.0/3"` (Sydney), `"UTC0"`.

Until the clock has synced, the panel shows time left instead of a finish
time, and durations instead of times of day. It never shows a time it is not
sure of.

## Refresh

Every change happens in place, without the panel flashing: only the pixels
that differ are redrawn, with a waveform strong enough not to leave the
previous image behind. Where the panel needs a clean slate, it turns black,
then white, then shows the new screen, which erases every trace of the old
one without the controller's flashing full refresh: at power-on, when Glance's
error or offline screen appears or goes away, after the idle picture, and as a
cleanup after 20 in-place changes or 30 minutes, once nobody has touched the
panel for a minute. The idle picture is cleared the same way, then gets its
greys from the last stage of Waveshare's grey waveform.

Events show at once: a job starting, pausing or finishing, a new target, a
page you opened. Readings follow at most once a minute in Glance, and every
ten seconds while you are using the Console. A shown temperature follows a
small change only after the reading has stayed a whole degree away for ten
seconds, so jitter around the target never costs a refresh.

If a previous image still shows faintly on your panel, the waveform's strength
is set by three numbers at the top of `alabaster_screen/epaper.py`.

## Recovery and diagnostics

- Press **Stop** in Thonny to interrupt `main.py` and regain the prompt.
- A boot screen that stays on **Joining Wi-Fi** or **Finding the printer**
  is replaced by the Connecting screen once that step fails; the shell
  prints the reason.
- `touch controller not answering, attempt 1: …` means the touch controller
  did not answer for a second after its reset. The Pico frees the I²C bus and
  resets it again, up to three times. The rest of the line says what the bus
  showed: `SDA low` means the controller was holding the bus, typically after
  a soft reboot cut a read short.
- `touch disabled: touch controller 0x48 not found` means all three failed:
  the display board is not making contact on GP6/GP7 or is installed in the
  wrong orientation. The screens still update; only touch is unavailable.
- Every touch prints one line in the shell, such as `touch: tap (150, 12)` or
  `touch: swipe 1`. No line while touching means no reports reach the Pico.
- `e-paper BUSY timeout` points to the SPI/reset/busy side of the board,
  especially GP13.
- `Wi-Fi connection failed, status -3` is a wrong password and `status -2` a
  network that was not found.
- `NTP failed` repeats every minute until the time server answers; check
  `NTP_HOST`.
- A repeated Moonraker connection message means Wi-Fi works but the hostname,
  port, trusted-client rule or API key does not.
- After an unexpected error the Pico prints the traceback and restarts itself
  ten seconds later, so the panel never keeps showing data from a program
  that has stopped.
- Hostnames ending in `.local` depend on mDNS support in the firmware and
  network. Use the printer's IPv4 address if name resolution fails.

## Development

`tools/render_pico_screens.py` renders every screen of both roles from sample
printer states to PNG on a computer, using the same code the Pico runs:

```bash
python3 tools/render_pico_screens.py out/pico
```

Text below 14 px uses MicroPython's built-in 8×8 font, which is drawn for that
pixel grid; larger text and figures use Source Code Pro. The fonts, the icons
and the boot screen's mark come from generators: `tools/gen_pico_fonts.py`
converts Source Code Pro (from the `@fontsource/source-code-pro` npm package),
`tools/gen_pico_icons.py` draws the icons, and `tools/gen_pico_splash.py`
rasterises the Alabaster mark from the path data in Alabaster's
`AlabasterMark.vue` and sets the name from the 30 px font.
`tools/gen_pico_idle.py` turns each `tools/art/idle/<name>.png`, any 296×128
image, into `alabaster_screen/idle/<name>.bin`, the two RAM planes the grey
refresh reads. It stretches the contrast and dithers to the four greys; an
image already in exactly those four (0, 85, 170 and 255) comes through
unchanged. A new picture also needs its name in `IDLE_IMAGES` in
`settings.py`. `tools/render_pico_screens.py` renders every picture back to
`idle.png`. Host-side tests live in
`tests/micropython_test.py`.

## Current boundaries

- Only the Waveshare 2.9-inch capacitive-touch Pico board is supported.
- The transport is local unencrypted WebSocket (`ws://`), matching a normal
  Moonraker LAN installation. It does not connect directly to an Internet
  endpoint.
- This target has host-side tests, but every release still requires a real
  panel test for image orientation, touch mapping, the keys, and both refresh
  waveforms.
