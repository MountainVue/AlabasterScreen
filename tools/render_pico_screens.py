#!/usr/bin/env python3
"""Render every Pico screen from sample printer states to PNG, on the host.

    python3 tools/render_pico_screens.py [output directory]

Runs the real Glance and Console code against the CPython fakes in tests/, so
what it draws is what the panel draws. Writes one PNG per screen at 3x and a
contact sheet, sheet.png.
"""

import pathlib
import struct
import sys
import zlib

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tests"))

import pico_fakes  # noqa: E402

pico_fakes.install()

import pico_samples as samples  # noqa: E402
from alabaster_screen import boot  # noqa: E402
from alabaster_screen.canvas import HEIGHT, WIDTH, Canvas  # noqa: E402
from alabaster_screen.console import HEAT, JOBS, MACHINE, ConsoleUi  # noqa: E402
from alabaster_screen.glance import GlanceUi  # noqa: E402
from alabaster_screen.settings import IDLE_IMAGES  # noqa: E402
from alabaster_screen.touch import TAP  # noqa: E402
from alabaster_screen.widgets import pressed  # noqa: E402

PAPER = (232, 230, 223)
INK = (26, 28, 31)


def boot_screens():
    for name, status in (
        ("wifi", boot.JOINING_WIFI),
        ("printer", boot.FINDING_PRINTER),
        ("klipper", boot.WAITING_FOR_KLIPPER),
        ("restarted", boot.RESTARTED),
    ):
        canvas = Canvas()
        boot.BootScreen(canvas).draw(status)
        yield "boot-" + name, canvas


def glance_screens():
    for name, build in samples.SCENES.items():
        canvas = Canvas()
        ui = GlanceUi(canvas, samples.Settings(), samples.FixedClock())
        ui.render(build(), samples.NOW_MS)
        yield "glance-" + name, canvas
    canvas = Canvas()
    ui = GlanceUi(canvas, samples.Settings(), samples.FixedClock())
    printer = samples.printing()
    ui.handle_key(1, printer, samples.NOW_MS)
    ui.render(printer, samples.NOW_MS)
    yield "glance-details", canvas
    canvas = Canvas()
    ui = GlanceUi(canvas, samples.Settings(), samples.FixedClock(synced=False))
    ui.render(samples.printing(), samples.NOW_MS)
    yield "glance-printing-unsynced", canvas


def console_screens():
    def make():
        canvas = Canvas()
        return canvas, ConsoleUi(canvas, samples.Settings(), samples.FixedClock(), lambda *args: None)

    for scene in ("printing", "paused", "heating", "ready", "done", "error", "offline"):
        canvas, ui = make()
        ui.render(samples.SCENES[scene](), samples.NOW_MS)
        yield "console-now-" + scene, canvas
    for page, name in ((HEAT, "heat"), (JOBS, "jobs"), (MACHINE, "machine")):
        canvas, ui = make()
        ui.page = page
        ui.render(samples.ready() if page != HEAT else samples.heating(), samples.NOW_MS)
        yield "console-" + name, canvas
    canvas, ui = make()
    printer = samples.printing()
    ui.render(printer, samples.NOW_MS)
    ui.handle_gesture((TAP, (250, 110)), printer, samples.NOW_MS)
    ui.render(printer, samples.NOW_MS)
    yield "console-confirm", canvas

    # A pressed control inverts on the screen it was pressed on.
    for name, page, build, point in (
        ("pause", 0, samples.printing, (100, 110)),
        ("preset", HEAT, samples.heating, (70, 105)),
        ("job", JOBS, samples.ready, (150, 30)),
        ("tile", MACHINE, samples.ready, (60, 30)),
    ):
        canvas, ui = make()
        ui.page = page
        printer = build()
        ui.render(printer, samples.NOW_MS)
        shown = bytes(canvas.buffer)
        ui.handle_gesture((TAP, point), printer, samples.NOW_MS)
        canvas.buffer[:] = shown
        pressed(canvas, *ui.take_pressed())
        yield "console-pressed-" + name, canvas


def png(path, canvases, scale, columns=1, gap=0):
    rows = (len(canvases) + columns - 1) // columns
    width = gap + columns * (WIDTH * scale + gap)
    height = gap + rows * (HEIGHT * scale + gap)
    image = bytearray(bytes((150, 150, 150)) * (width * height))
    for index, canvas in enumerate(canvases):
        ox = gap + (index % columns) * (WIDTH * scale + gap)
        oy = gap + (index // columns) * (HEIGHT * scale + gap)
        for y in range(HEIGHT):
            line = b"".join(bytes(PAPER if canvas.pixel(x, y) else INK) * scale for x in range(WIDTH))
            for dy in range(scale):
                start = ((oy + y * scale + dy) * width + ox) * 3
                image[start:start + len(line)] = line
    raw = b"".join(b"\x00" + bytes(image[y * width * 3:(y + 1) * width * 3]) for y in range(height))

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    path.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(raw, 9))
        + chunk(b"IEND", b"")
    )


def idle_png(path, names, scale=2, gap=10):
    """The idle images as the panel's grey waveform reads their two planes, one below the other."""
    from alabaster_screen import idle

    greys = {(0, 0): PAPER, (0, 1): (170, 169, 164), (1, 0): (96, 97, 98), (1, 1): INK}
    width = WIDTH * scale
    rows = []
    for name in names:
        new, old = idle.planes(name)
        for y in range(HEIGHT):
            line = b"".join(
                bytes(greys[(old[(y >> 3) * WIDTH + x] >> (y & 7) & 1, new[(y >> 3) * WIDTH + x] >> (y & 7) & 1)]) * scale
                for x in range(WIDTH)
            )
            rows.extend([b"\x00" + line] * scale)
        rows.extend([b"\x00" + bytes((150, 150, 150)) * width] * gap)
    height = len(rows)

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    path.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(b"".join(rows), 9))
        + chunk(b"IEND", b"")
    )


def main():
    out = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "out" / "pico"
    out.mkdir(parents=True, exist_ok=True)
    screens = list(boot_screens()) + list(glance_screens()) + list(console_screens())
    for name, canvas in screens:
        png(out / (name + ".png"), [canvas], 3)
    png(out / "sheet.png", [canvas for _, canvas in screens], 2, columns=2, gap=10)
    idle_png(out / "idle.png", IDLE_IMAGES)
    print("rendered", len(screens), "screens to", out)


if __name__ == "__main__":
    main()
