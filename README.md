# AlabasterScreen

Your Klipper printer on a touchscreen beside it: progress, temperatures and the
controls you reach for. The companion to
[Alabaster](https://github.com/MountainVue/Alabaster), in its style, its
language and its translations.

![The Home page of an idle printer](docs/images/home.png)

> Early development.

It speaks English, Norwegian, Arabic, Bulgarian, Cantonese, Chinese (simplified
and traditional), Czech, Dutch, French, German, Hebrew, Hungarian, Italian,
Japanese, Korean, Polish, Russian, Slovenian, Spanish, Swedish, Turkish and
Ukrainian.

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

The script compiles the program, which takes a few minutes, and starts it as a
service. If KlipperScreen is running, it asks before turning it off, because
only one program can use the screen.

## Update

The script also adds AlabasterScreen to Moonraker's update manager, so you can
update it from the screen itself, Alabaster, Mainsail or Fluidd. After an update
the screen compiles the new version, which takes a few minutes, and shows how
far it has come.

## Configure

Most settings are on the screen, under **More > Settings**. They are saved in
`.AlabasterScreen.conf` in `printer_data/config`, a hidden file you can also
edit yourself. Restart AlabasterScreen after a change there.
[The example](config/AlabasterScreen.conf.example) explains every option.

## Uninstall

```bash
~/AlabasterScreen/scripts/install.sh --uninstall
```

To go back to KlipperScreen:

```bash
sudo systemctl enable --now KlipperScreen
```

## If something is wrong

If the screen stays dark, the log usually says why:

```bash
journalctl -u AlabasterScreen -n 50
```

## Development

[docs/architecture.md](docs/architecture.md) describes how it is built and how
to run the tests and the simulator without a printer.

## License

GPL-3.0, as Alabaster.
