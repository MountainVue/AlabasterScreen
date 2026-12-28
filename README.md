# AlabasterScreen

Your Klipper printer on a touchscreen beside it: progress, temperatures and the
controls you reach for. The companion to
[Alabaster](https://github.com/MountainVue/Alabaster), in its style, its
language and its translations.

> Early development. Every page works: Home, Heat, Move, Filament, Mesh and
> Tune, and under More: files, outputs, macros, camera, Z offset, bed screws,
> input shaper, console, power, network, updates, system, limits, notices,
> history and settings. A tile is dimmed when the printer does not have what it
> needs.

## What you need

- A printer whose Linux host runs Klipper and Moonraker, with a Debian-based
  system such as Raspberry Pi OS.
- A landscape touchscreen of at least 800×480, connected to that host.

## Install

Log in to the printer's host as the user that runs Klipper:

```bash
cd ~
git clone https://github.com/MountainVue/AlabasterScreen.git
./AlabasterScreen/scripts/install.sh
```

The script compiles the program, which takes a few minutes, starts it as a
service, and adds this to `moonraker.conf`, so it updates from Alabaster,
Mainsail or Fluidd like the rest:

```ini
[update_manager AlabasterScreen]
type: git_repo
path: ~/AlabasterScreen
origin: https://github.com/MountainVue/AlabasterScreen.git
primary_branch: main
managed_services: AlabasterScreen
system_dependencies: scripts/system-dependencies.json
```

If KlipperScreen is running, the script asks before turning it off, because only
one program can use the screen. To go back:

```bash
./AlabasterScreen/scripts/install.sh --uninstall
sudo systemctl enable --now KlipperScreen
```

After an update the screen compiles the new version before it starts, which
takes a few minutes. It shows how far it has come meanwhile.

## Camera

More > Camera works when Moonraker has a camera configured and enabled. It
shows the first one, with a new picture every second, from the camera's snapshot
URL. The URL must be `http`, or a path on the printer such as
`/webcam/?action=snapshot`, and give a JPEG.

## Updates

More > Updates lists what Moonraker keeps up to date. Opening it looks for new
versions of what comes from MountainVue. The rest is checked when you press
Check, which can take minutes. Installing asks first, and waits until no print
is active or paused.

Once a day the screen looks for a new version of itself. When there is one, an
icon beside the time and a line in More > Notices lead to Updates. **More >
Settings > AlabasterScreen updates** has the hours between checks, at most 24,
or turns them off. It can also install a new version by itself, after the
printer has been idle for the minutes you choose: no touch, no print and no
heater on. That is off until you turn it on. The screen then restarts and
compiles, which takes a few minutes.

## System

More > System shows how the printer's computer is doing: processor, memory,
temperature, uptime, free space and, on a Raspberry Pi, whether it gets enough
voltage. From there you can restart Klipper, the firmware, Moonraker, this screen
or the computer, or shut the computer down. Each asks first, and only the screen
can be restarted during a print.

## Power

More > Power switches the devices in Moonraker's `[power]` sections. Turning one
off asks first. It also opens when Klipper has stopped.

## Console

More > Console shows what Klipper answers, and sends the G-code you type. Tap a
sent command to use it again. Sending waits until a print is done.

## Network

More > Network shows this computer's address and lets you choose its Wi-Fi
network. That needs NetworkManager and a permission that `install.sh` adds, so run
the script again if you installed AlabasterScreen before this page existed.

## Settings

To skip the logo on launch, turn off **More > Settings > General > Startup animation**.
The change applies on the next launch.

When no print is running and nobody has touched the screen for 10 minutes, it
turns into a large clock with the temperatures. Touch it to return to
where you were. A print started from anywhere opens Home. Choose the time, or turn it off, with **Clock after**
in the same place.

More > Settings has the language, turning the picture 180°, inverting the Z
direction for a printer whose bed moves, your material presets, which you can
add, change and delete, what the graph on Heat draws: its lines, time span and scale, and
heater power, and whether the bed mesh is shown in 2D or 3D. They take effect at
once.

They are saved in `.AlabasterScreen.conf` in `printer_data/config`, where you can
also rotate by 90°. It is a hidden file: turn on hidden files in Alabaster,
Mainsail or Fluidd to see it. Restart AlabasterScreen after a change there.

If the screen stays dark, see why with `journalctl -u AlabasterScreen -n 50`.

## Development

[docs/architecture.md](docs/architecture.md) describes how it is built and how
to run the tests and the simulator without a printer.

## License

GPL-3.0, as Alabaster.
