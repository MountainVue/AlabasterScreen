#!/usr/bin/env python3
"""Generate the Pico target's boot-screen bitmaps.

    python3 tools/gen_pico_splash.py

Rasterises the Alabaster mark from the path data in Alabaster's
AlabasterMark.vue and sets the name in Source Code Pro Bold from the generated
font module, so the boot screen can be drawn before any font is loaded.
"""

import importlib.util
import pathlib

TARGET = pathlib.Path(__file__).resolve().parents[1] / "targets" / "pico_micropython" / "alabaster_screen"
OUT = TARGET / "splash.py"

MARK_SIZE = 96
NAME = "Alabaster"
NAME_FONT = "scp_700_30"
# At 1.5 pixels per unit, edges on half units cover exactly half a pixel; a
# lower threshold keeps the rectangles' corners square instead of notched.
COVERAGE_THRESHOLD = 0.4
SAMPLES = 4


def _rect(x, y, w, h):
    return [(x, y), (x + w, y), (x + w, y + h), (x, y + h)]


def _rounded(x, y, w, h, r):
    return [(x + r, y), (x + w - r, y), (x + w, y + r), (x + w, y + h - r),
            (x + w - r, y + h), (x + r, y + h), (x, y + h - r), (x, y + r)]


# AlabasterMark.vue's pieces in its 64-unit viewBox, in paint order. On screen
# colour separates the gantry and print head from the frame they cross; in one
# bit they are separated by a white gap instead. The yellow printed part is
# left out: in one colour it can only be a slot in the bed, which reads as a
# notch in the frame.
PIECES = (
    (False, [(25, 5), (39, 5), (48, 28), (39, 28), (32, 13), (25, 28), (16, 28)]),
    (False, [(16, 28), (25, 28), (13, 59), (4, 59)]),
    (False, [(39, 28), (48, 28), (60, 59), (51, 59)]),
    (False, [(13, 52), (51, 52), (55, 59), (9, 59)]),
    (True, _rect(9, 25, 16, 6)),
    (True, _rect(39, 25, 16, 6)),
    (True, _rounded(26, 21, 12, 14, 1)),
    (False, _rect(28, 36, 8, 7)),
    (False, [(28, 43), (32, 49), (36, 43)]),
)


def _inside(polygon, x, y):
    hit = False
    j = len(polygon) - 1
    for i in range(len(polygon)):
        xi, yi = polygon[i]
        xj, yj = polygon[j]
        if (yi > y) != (yj > y) and x < (xj - xi) * (y - yi) / (yj - yi) + xi:
            hit = not hit
        j = i
    return hit


def _mask(polygon, size):
    scale = 64 / size
    step = 1 / SAMPLES
    mask = [[False] * size for _ in range(size)]
    for py in range(size):
        for px in range(size):
            covered = sum(
                _inside(polygon, (px + (sx + 0.5) * step) * scale, (py + (sy + 0.5) * step) * scale)
                for sy in range(SAMPLES)
                for sx in range(SAMPLES)
            )
            mask[py][px] = covered / SAMPLES ** 2 >= COVERAGE_THRESHOLD
    return mask


def mark(size):
    """The mark as rows of booleans, True for ink."""
    ink = [[False] * size for _ in range(size)]
    for in_front, polygon in PIECES:
        mask = _mask(polygon, size)
        if in_front:
            for y in range(size):
                for x in range(size):
                    if mask[y][x]:
                        for dy in (-1, 0, 1):
                            for dx in (-1, 0, 1):
                                if 0 <= y + dy < size and 0 <= x + dx < size:
                                    ink[y + dy][x + dx] = False
        for y in range(size):
            for x in range(size):
                if mask[y][x]:
                    ink[y][x] = True
    return ink


def name():
    """The name as rows of booleans and the baseline's row, set as Canvas.text sets it."""
    spec = importlib.util.spec_from_file_location(NAME_FONT, TARGET / "fonts" / (NAME_FONT + ".py"))
    font = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(font)
    glyphs = []
    x = 0
    for character in NAME:
        index = font.CHARS.index(character) * 6
        offset = font.GLYPHS[index] << 8 | font.GLYPHS[index + 1]
        width, height = font.GLYPHS[index + 2], font.GLYPHS[index + 3]
        offset_x, offset_y = font.GLYPHS[index + 4] - 128, font.GLYPHS[index + 5] - 128
        glyphs.append((x + offset_x, -offset_y - height, width, height, offset))
        x += font.ADVANCE
    top = min(g[1] for g in glyphs)
    bottom = max(g[1] + g[3] for g in glyphs)
    left = min(g[0] for g in glyphs)
    right = max(g[0] + g[2] for g in glyphs)
    ink = [[False] * (right - left) for _ in range(bottom - top)]
    for gx, gy, width, height, offset in glyphs:
        stride = (width + 7) // 8
        for row in range(height):
            for column in range(width):
                if font.BITMAP[offset + row * stride + (column >> 3)] & (0x80 >> (column & 7)):
                    ink[gy - top + row][gx - left + column] = True
    return ink, -top, left


def hlsb(ink):
    """Pack rows of booleans as MicroPython's MONO_HLSB, set bits for ink."""
    stride = (len(ink[0]) + 7) // 8
    packed = bytearray(stride * len(ink))
    for y, row in enumerate(ink):
        for x, on in enumerate(row):
            if on:
                packed[y * stride + (x >> 3)] |= 0x80 >> (x & 7)
    return bytes(packed)


def build():
    name_ink, baseline, left = name()
    return (
        '"""The Alabaster mark and name for the boot screen, generated by tools/gen_pico_splash.py. Do not edit."""\n\n'
        "# MONO_HLSB, set bits are ink. Bytearrays because FrameBuffer needs a writable buffer.\n"
        "MARK_SIZE = %d\n"
        "MARK = bytearray(%r)\n"
        "NAME_WIDTH = %d\n"
        "NAME_HEIGHT = %d\n"
        "# Rows from the top of the name to its baseline, and its first column's offset from the pen.\n"
        "NAME_BASELINE = %d\n"
        "NAME_LEFT = %d\n"
        "NAME = bytearray(%r)\n"
    ) % (MARK_SIZE, hlsb(mark(MARK_SIZE)), len(name_ink[0]), len(name_ink), baseline, left, hlsb(name_ink))


def main():
    OUT.write_text(build(), encoding="utf-8", newline="\n")
    print("wrote", OUT)


if __name__ == "__main__":
    main()
