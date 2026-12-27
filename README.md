# AlabasterScreen

Your Klipper printer's state on a screen beside it: progress, temperatures
and system health at a glance. The companion to
[Alabaster](https://github.com/MountainVue/Alabaster), in its language and its
translations.

It runs on two kinds of hardware:

- **A touchscreen on the printer's Raspberry Pi**, installed and updated like
  KlipperScreen.
- **An e-paper panel on a Raspberry Pi Pico 2 W**, which joins your Wi-Fi and
  talks to Moonraker on its own. It keeps showing the last state with the
  power off.

AlabasterScreen picks a layout for the screen it finds, or the one you name in
`AlabasterScreen.conf`.

> Early development. The e-paper layout and the first touchscreen pages (Home
> and Heat) render in the simulator, but there is nothing to install on a
> Raspberry Pi yet. An experimental MicroPython target is available for the Waveshare
> Pico-CapTouch-ePaper-2.9 on a Pico 2 W. See
> [targets/pico_micropython](targets/pico_micropython/README.md).

## Pico 2 W e-paper target

The first hardware target runs on official Pico 2 W MicroPython. It connects
directly to Moonraker in one of two roles: **Glance**, which shows when the
print will be done and whether anything is wrong, readable from across the
room; or **Console**, with pause, cancel, preheat, reprint and machine
controls for a printer that has no other interface. Installation
and configuration are documented in the
[target README](targets/pico_micropython/README.md).

## Building

```bash
docker build -t alabaster-screen-dev -f tools/dev.Dockerfile tools
docker run --rm -v "$PWD":/src -v alabaster-screen-build:/build alabaster-screen-dev \
  sh -c "cmake -S /src -B /build -G Ninja && cmake --build /build && ctest --test-dir /build --output-on-failure"
```

Render every screen state to PNG:

```bash
docker run --rm -v "$PWD":/src -v alabaster-screen-build:/build -w /src alabaster-screen-dev \
  /build/alabaster-screen-sim --lang en --scale 3 --out out fixtures/*.json
docker run --rm -v "$PWD":/src -v alabaster-screen-build:/build -w /src alabaster-screen-dev \
  /build/alabaster-screen-sim --size 800x480 --depth color --scale 1 --lang en --out out fixtures/touch/*.json
```

## License

GPL-3.0, as Alabaster.
