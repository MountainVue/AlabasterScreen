#!/usr/bin/env python3
"""Generate the Pico target's 1-bit icons.

    python3 tools/gen_pico_icons.py

Each icon is an implicit shape on [-1, 1]², sampled at pixel centres, so one
definition yields every size. The output module holds MONO_HLSB bitmaps for
FrameBuffer.blit. Hand-tuned pixel art can replace any entry later by editing
the shape or overriding its bitmap here.
"""

import math
import pathlib

OUT = pathlib.Path(__file__).resolve().parents[1] / "targets" / "pico_micropython" / "alabaster_screen" / "icons.py"


def _ring(u, v, outer, inner):
    return inner <= math.hypot(u, v) <= outer


def _segment(u, v, ax, ay, bx, by, width):
    dx, dy = bx - ax, by - ay
    t = max(0, min(1, ((u - ax) * dx + (v - ay) * dy) / (dx * dx + dy * dy)))
    return math.hypot(u - ax - t * dx, v - ay - t * dy) <= width


def _teardrop(u, v, cx, cy, r, top):
    if math.hypot(u - cx, v - cy) <= r:
        return True
    if top <= v < cy:
        return abs(u - cx - 0.15 * (cy - v)) <= r * ((v - top) / (cy - top)) ** 1.3
    return False


def hotend(u, v, s):
    block = -0.85 <= v <= -0.1 and abs(u) <= 0.8
    taper = -0.1 < v <= 0.55 and abs(u) <= 0.5 - (v + 0.1) * 0.55
    tip = 0.55 < v <= 0.9 and abs(u) <= 0.14
    return block or taper or tip


def bed(u, v, s):
    plate = 0.35 <= v <= 0.62 and abs(u) <= 0.95
    feet = 0.62 < v <= 0.92 and (abs(u + 0.75) <= 0.1 or abs(u - 0.75) <= 0.1)
    waves = any(_segment(u, v, x0, -0.85, x0, 0.12, 0.11) for x0 in (-0.5, 0.0, 0.5))
    return plate or feet or (waves and round((v + 1) * s / 2) % 3 != 0)


def fan(u, v, s):
    d = math.hypot(u, v)
    if d <= 0.2:
        return True
    if d > 0.95 or d < 0.3:
        return False
    a = math.atan2(v, u)
    return any(abs(((a - k * math.pi / 2 - d * 1.3) + math.pi) % (2 * math.pi) - math.pi) < 0.42 for k in range(4))


def thermo(u, v, s):
    stem = abs(u) <= 0.22 and -0.9 <= v <= 0.4
    bulb = math.hypot(u, v - 0.55) <= 0.38
    hole = abs(u) <= 0.08 and -0.75 <= v <= -0.1
    return (stem or bulb) and not hole


def layers(u, v, s):
    return abs(u) <= 0.9 and any(abs(v - y0) <= 0.12 for y0 in (-0.6, 0.0, 0.6))


def clock(u, v, s):
    return _ring(u, v, 0.98, 0.76) or _segment(u, v, 0, 0, 0, -0.55, 0.11) or _segment(u, v, 0, 0, 0.4, 0.15, 0.11)


def spool(u, v, s):
    return _ring(u, v, 0.98, 0.78) or _ring(u, v, 0.55, 0.38) or math.hypot(u, v) <= 0.12


def check(u, v, s):
    return _segment(u, v, -0.75, 0.0, -0.25, 0.55, 0.17) or _segment(u, v, -0.25, 0.55, 0.8, -0.6, 0.17)


def cross(u, v, s):
    return _segment(u, v, -0.65, -0.65, 0.65, 0.65, 0.17) or _segment(u, v, -0.65, 0.65, 0.65, -0.65, 0.17)


def pause(u, v, s):
    return abs(v) <= 0.8 and (abs(u + 0.4) <= 0.2 or abs(u - 0.4) <= 0.2)


def stop(u, v, s):
    return abs(u) <= 0.7 and abs(v) <= 0.7


def play(u, v, s):
    return -0.6 <= u <= 0.8 and abs(v) <= (0.8 - u) * 0.6


def warning(u, v, s):
    inside = v <= 0.85 and abs(u) <= (v + 0.95) * 0.55
    hole = -0.55 <= v <= 0.68 and abs(u) <= (v + 0.59) * 0.55
    mark = abs(u) <= 0.1 and (-0.25 <= v <= 0.3 or 0.42 <= v <= 0.56)
    return inside and (not hole or mark)


def wifi_off(u, v, s):
    arcs = any(_ring(u, v - 0.7, r, r - 0.18) and v - 0.7 <= -abs(u) * 0.6 for r in (0.55, 1.05, 1.5))
    dot = math.hypot(u, v - 0.72) <= 0.16
    slash = _segment(u, v, -0.85, -0.85, 0.85, 0.85, 0.1)
    gap = _segment(u, v, -0.85, -0.85, 0.85, 0.85, 0.22)
    return ((arcs or dot) and not gap) or slash


def gauge(u, v, s):
    arc = _ring(u, v - 0.3, 0.95, 0.72) and v <= 0.35
    needle = _segment(u, v, 0, 0.3, 0.45, -0.25, 0.12)
    return arc or needle or math.hypot(u, v - 0.3) <= 0.2


def flame(u, v, s):
    return _teardrop(u, v, 0.0, 0.3, 0.66, -0.98) and not _teardrop(u, v, 0.02, 0.5, 0.3, -0.05)


def menu(u, v, s):
    return any(abs(v - r) <= 0.13 and (abs(u + 0.78) <= 0.13 or -0.4 <= u <= 0.9) for r in (-0.65, 0.0, 0.65))


def gear(u, v, s):
    d = math.hypot(u, v)
    tooth = math.cos(math.atan2(v, u) * 8) > 0.2 and d <= 0.98
    return (d <= 0.72 or tooth) and d >= 0.32


def bulb(u, v, s):
    glass = math.hypot(u, v + 0.2) <= 0.62 and math.hypot(u, v + 0.2) > 0.36
    base = 0.45 <= v <= 0.9 and abs(u) <= 0.3 and round((v + 1) * s) % 3 != 0
    return glass or base


def bulb_on(u, v, s):
    rays = any(
        _segment(u, v, math.cos(t) * 0.82, math.sin(t) * 0.82 - 0.15, math.cos(t) * 0.98, math.sin(t) * 0.98 - 0.15, 0.06)
        for t in (-math.pi / 2, -math.pi / 4, -3 * math.pi / 4, 0, math.pi)
    )
    return bulb(u * 1.35, v * 1.35, s) or rays


def motor(u, v, s):
    frame = abs(u) <= 0.85 and abs(v) <= 0.85 and not (abs(u) <= 0.65 and abs(v) <= 0.65)
    return frame or math.hypot(u, v) <= 0.32


def home(u, v, s):
    roof = v <= 0 and abs(u) <= v + 0.95
    body = 0 <= v <= 0.9 and abs(u) <= 0.65
    door = 0.35 <= v <= 0.9 and abs(u) <= 0.2
    return (roof or body) and not door


def restart(u, v, s):
    arc = _ring(u, v, 0.85, 0.6) and not (u > 0 and v < 0 and abs(v) > u * 0.3)
    head = 0.25 <= u <= 0.95 and -0.95 <= v <= -0.15 and u - 0.25 <= (v + 0.95) * 0.9
    return arc or head


SHAPES = {
    "hotend": hotend, "bed": bed, "fan": fan, "thermo": thermo, "layers": layers, "clock": clock,
    "spool": spool, "check": check, "cross": cross, "pause": pause, "stop": stop, "play": play,
    "warning": warning, "wifi_off": wifi_off, "gauge": gauge, "flame": flame, "menu": menu,
    "gear": gear, "bulb": bulb, "bulb_on": bulb_on, "motor": motor, "home": home, "restart": restart,
}

SIZES = {12: SHAPES, 14: SHAPES, 16: SHAPES, 22: ("wifi_off",), 24: ("warning",), 28: ("check", "cross")}


def render(shape, size):
    stride = (size + 7) // 8
    rows = bytearray(stride * size)
    for y in range(size):
        for x in range(size):
            u = (x + 0.5) / size * 2 - 1
            v = (y + 0.5) / size * 2 - 1
            if shape(u, v, size):
                rows[y * stride + (x >> 3)] |= 0x80 >> (x & 7)
    return bytes(rows)


def main():
    index = {}
    bitmap = bytearray()
    for size, names in SIZES.items():
        for name in names:
            index["%s/%d" % (name, size)] = len(bitmap)
            bitmap.extend(render(SHAPES[name], size))
    OUT.write_text(
        '"""1-bit icons, generated by tools/gen_pico_icons.py. Do not edit."""\n\n'
        "# \"name/size\": offset of a size x size MONO_HLSB bitmap in BITMAP.\n"
        "INDEX = %r\n"
        "# A bytearray because FrameBuffer needs a writable buffer.\n"
        "BITMAP = bytearray(%r)\n" % (index, bytes(bitmap)),
        encoding="utf-8",
        newline="\n",
    )
    print("wrote", OUT, len(index), "icons,", len(bitmap), "bytes")


if __name__ == "__main__":
    main()
