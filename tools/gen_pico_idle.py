#!/usr/bin/env python3
"""Generate the Pico target's idle-screen images.

    python3 tools/gen_pico_idle.py

Converts every tools/art/idle/<name>.png, any 296x128 RGB image, into the
panel's four grey levels and the two RAM planes the 4-grey waveform reads,
and writes them to alabaster_screen/idle/<name>.bin: RAM 0x24's plane, then
RAM 0x26's, each landscape MONO_VLSB like the canvas. A binary file is read
straight into memory, where a module of the same data would first have to be
compiled on the Pico. IDLE_IMAGES in settings.py lists the names.
"""

import pathlib
import struct
import zlib

ROOT = pathlib.Path(__file__).resolve().parents[1]
SOURCES = ROOT / "tools" / "art" / "idle"
OUT = ROOT / "targets" / "pico_micropython" / "alabaster_screen" / "idle"

WIDTH, HEIGHT = 296, 128
WHITE, LIGHT, DARK, BLACK = 0, 1, 2, 3


def read_png(path):
    """Rows of (r, g, b) from an 8-bit, non-interlaced RGB or RGBA PNG."""
    data = path.read_bytes()
    position = 8
    compressed = b""
    while position < len(data):
        length, kind = struct.unpack(">I4s", data[position:position + 8])
        body = data[position + 8:position + 8 + length]
        position += 12 + length
        if kind == b"IHDR":
            width, height, depth, colour, _, _, interlace = struct.unpack(">IIBBBBB", body)
            if depth != 8 or colour not in (2, 6) or interlace:
                raise ValueError("expected an 8-bit, non-interlaced RGB or RGBA PNG")
            channels = 3 if colour == 2 else 4
        elif kind == b"IDAT":
            compressed += body
    raw = zlib.decompress(compressed)
    stride = width * channels
    previous = bytearray(stride)
    rows = []
    index = 0
    for _ in range(height):
        kind = raw[index]
        line = bytearray(raw[index + 1:index + 1 + stride])
        index += 1 + stride
        for x in range(stride):
            left = line[x - channels] if x >= channels else 0
            up = previous[x]
            corner = previous[x - channels] if x >= channels else 0
            if kind == 1:
                line[x] = (line[x] + left) & 0xFF
            elif kind == 2:
                line[x] = (line[x] + up) & 0xFF
            elif kind == 3:
                line[x] = (line[x] + (left + up) // 2) & 0xFF
            elif kind == 4:
                estimate = left + up - corner
                distances = abs(estimate - left), abs(estimate - up), abs(estimate - corner)
                predictor = left if distances[0] <= distances[1] and distances[0] <= distances[2] else (
                    up if distances[1] <= distances[2] else corner)
                line[x] = (line[x] + predictor) & 0xFF
        rows.append([tuple(line[x * channels:x * channels + 3]) for x in range(width)])
        previous = line
    return rows


def levels(rows):
    """Each pixel as one of the four levels, Floyd-Steinberg dithered by brightness.

    Brightness is first stretched so the darkest and lightest 2 % reach black
    and white: four levels leave no room to waste on a photo's flat contrast.
    An image already drawn in the four greys (0, 85, 170, 255) is unchanged by
    the stretch and carries no error to spread, so it comes through pixel for
    pixel.
    """
    if len(rows) != HEIGHT or len(rows[0]) != WIDTH:
        raise ValueError("the idle image must be %dx%d" % (WIDTH, HEIGHT))
    brightness = [[(r * 299 + g * 587 + b * 114) / 1000 for r, g, b in row] for row in rows]
    ordered = sorted(value for row in brightness for value in row)
    low = ordered[len(ordered) * 2 // 100]
    high = ordered[len(ordered) * 98 // 100 - 1]
    if high > low:
        brightness = [[max(0.0, min(255.0, (value - low) * 255 / (high - low))) for value in row] for row in brightness]
    image = []
    for y in range(HEIGHT):
        row = []
        for x in range(WIDTH):
            value = brightness[y][x]
            step = max(0, min(3, round(value / 85)))
            error = value - step * 85
            row.append(BLACK - step)
            for dx, dy, weight in ((1, 0, 7), (-1, 1, 3), (0, 1, 5), (1, 1, 1)):
                if 0 <= x + dx < WIDTH and y + dy < HEIGHT:
                    brightness[y + dy][x + dx] += error * weight / 16
        image.append(row)
    return image


def planes(image):
    """The two RAM planes as landscape MONO_VLSB, set bits as the 4-grey waveform reads them.

    Waveshare's Gray4 table picks a level from (RAM 0x26 bit, RAM 0x24 bit):
    (0, 0) white, (0, 1) light, (1, 0) dark, (1, 1) black.
    """
    new = bytearray(WIDTH * HEIGHT // 8)
    old = bytearray(WIDTH * HEIGHT // 8)
    for y, row in enumerate(image):
        for x, level in enumerate(row):
            index, mask = (y >> 3) * WIDTH + x, 1 << (y & 7)
            if level in (LIGHT, BLACK):
                new[index] |= mask
            if level in (DARK, BLACK):
                old[index] |= mask
    return bytes(new), bytes(old)


def sources():
    """The source images by name, in name order."""
    return {path.stem: path for path in sorted(SOURCES.glob("*.png"))}


def build(source):
    new, old = planes(levels(read_png(source)))
    return new + old


def main():
    names = sources()
    for name, source in names.items():
        (OUT / (name + ".bin")).write_bytes(build(source))
    for stale in OUT.glob("*.bin"):
        if stale.stem not in names:
            stale.unlink()
    print("wrote", len(names), "images to", OUT)


if __name__ == "__main__":
    main()
