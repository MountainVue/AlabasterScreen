"""Landscape drawing surface and its conversion to the portrait panel's RAM."""

import framebuf
import math

from . import icons as _icons


WIDTH = 296
HEIGHT = 128
PANEL_WIDTH = HEIGHT
PANEL_HEIGHT = WIDTH
FRAME_BYTES = WIDTH * HEIGHT // 8

BLACK = 0
WHITE = 1

LEFT = 0
RIGHT = 1
CENTER = 2

ELLIPSIS = "…"

# The fonts carry printable ASCII plus ° · …; file names can hold anything.
_TRANSLITERATION = {
    "æ": "ae", "ø": "o", "å": "a", "Æ": "AE", "Ø": "O", "Å": "A",
    "ä": "a", "ö": "o", "ü": "u", "Ä": "A", "Ö": "O", "Ü": "U",
    "é": "e", "è": "e", "É": "E", "ß": "ss", "–": "-", "—": "-",
}

# blit() compares its key after the palette is applied, so a two-entry palette
# turns a glyph's set bits into the ink colour and its clear bits into the key.
_INK_ON_WHITE = framebuf.FrameBuffer(bytearray((0x80,)), 2, 1, framebuf.MONO_HLSB)
_INK_ON_BLACK = framebuf.FrameBuffer(bytearray((0x40,)), 2, 1, framebuf.MONO_HLSB)


class Font:
    def __init__(self, module):
        self.advance = module.ADVANCE
        self.digit_height = module.DIGIT_HEIGHT
        self._chars = module.CHARS
        self._glyphs = module.GLYPHS
        self._bitmap = memoryview(module.BITMAP)
        self._cache = {}

    def glyph(self, character):
        """Return (FrameBuffer, width, height, x offset, y offset), or None."""
        cached = self._cache.get(character)
        if cached is not None:
            return cached
        index = self._chars.find(character)
        if index < 0:
            index = self._chars.find("?")
            if index < 0:
                return None
        record = self._glyphs[index * 6:index * 6 + 6]
        offset = (record[0] << 8) | record[1]
        width, height = record[2], record[3]
        size = ((width + 7) // 8) * height
        buffer = self._bitmap[offset:offset + size]
        glyph = (
            framebuf.FrameBuffer(buffer, max(width, 1), max(height, 1), framebuf.MONO_HLSB) if size else None,
            width,
            height,
            record[4] - 128,
            record[5] - 128,
        )
        self._cache[character] = glyph
        return glyph

    def width(self, text, tracking=0):
        return len(text) * (self.advance + tracking) - tracking if text else 0

    def fit(self, text, max_width, tracking=0):
        """Shorten text with an ellipsis until it fits max_width."""
        if self.width(text, tracking) <= max_width:
            return text
        keep = max(0, (max_width + tracking) // (self.advance + tracking) - 1)
        return text[:keep].rstrip() + ELLIPSIS


class StockFont(Font):
    """MicroPython's built-in 8x8 font, drawn pixel for pixel at small sizes.

    Source Code Pro breaks up below 14 px in one bit per pixel; this font was
    drawn for that grid. Its glyphs go through the same blit as the bitmap
    fonts, so both mix freely on one line of layout.
    """

    # Column bytes, bit 0 at the top, for the three characters it lacks.
    _EXTRA = {
        "°": b"\x00\x06\x09\x09\x06\x00\x00\x00",
        "·": b"\x00\x00\x00\x18\x18\x00\x00\x00",
        "…": b"\x00\x40\x00\x40\x00\x40\x00\x00",
    }

    def __init__(self):
        self.advance = 8
        self.digit_height = 7
        self._cache = {}

    def glyph(self, character):
        cached = self._cache.get(character)
        if cached is not None:
            return cached
        extra = self._EXTRA.get(character)
        buffer = bytearray(extra) if extra else bytearray(8)
        cell = framebuf.FrameBuffer(buffer, 8, 8, framebuf.MONO_VLSB)
        if not extra:
            cell.text(character, 0, 0, 1)
        # Capitals sit on rows 0-6, so the baseline is under row 6.
        glyph = (cell, 8, 8, 0, -1)
        self._cache[character] = glyph
        return glyph


STOCK = "stock"
_fonts = {}


def font(name):
    """Return a font: "stock", or a Source Code Pro size such as "700_16"."""
    loaded = _fonts.get(name)
    if loaded is None:
        if name == STOCK:
            loaded = StockFont()
        else:
            package = __name__.rsplit(".", 1)[0] + ".fonts"
            loaded = Font(__import__(package + ".scp_" + name, None, None, ("ADVANCE",)))
        _fonts[name] = loaded
    return loaded


def printable(value):
    """Return value as text the fonts can draw, transliterating where needed."""
    text = str(value)
    for character in text:
        if not 32 <= ord(character) < 127 and character not in "°·…":
            break
    else:
        return text
    return "".join(
        character if 32 <= ord(character) < 127 or character in "°·…"
        else _TRANSLITERATION.get(character, "?")
        for character in text
    )


def _corner_insets(radius):
    insets = []
    for row in range(radius):
        dy = row + 0.5 - radius
        insets.append(max(0, math.ceil(radius - math.sqrt(radius * radius - dy * dy) - 0.5)))
    return insets


_insets = {}


class Canvas:
    """A 296x128 landscape canvas for a panel mounted at 0 or 180 degrees.

    The canvas is MONO_VLSB so that each byte already holds eight pixels of one
    panel row: turning it into portrait panel RAM is a byte transpose rather
    than a per-pixel rotation.
    """

    def __init__(self, rotation=0):
        if rotation not in (0, 180):
            raise ValueError("rotation must be 0 or 180")
        self.rotation = rotation
        self.buffer = bytearray(FRAME_BYTES)
        self._frame = framebuf.FrameBuffer(self.buffer, WIDTH, HEIGHT, framebuf.MONO_VLSB)
        self._panel = bytearray(FRAME_BYTES)
        self.clear()

    def clear(self, color=WHITE):
        self._frame.fill(color)

    def pixel(self, x, y):
        return self._frame.pixel(x, y)

    def set_pixel(self, x, y, color=BLACK):
        self._frame.pixel(x, y, color)

    def fill_rect(self, x, y, width, height, color=BLACK):
        if width > 0 and height > 0:
            self._frame.fill_rect(x, y, width, height, color)

    def hline(self, x, y, width, color=BLACK):
        if width > 0:
            self._frame.hline(x, y, width, color)

    def vline(self, x, y, height, color=BLACK):
        if height > 0:
            self._frame.vline(x, y, height, color)

    def round_fill(self, x, y, width, height, radius, color=BLACK):
        radius = min(radius, width // 2, height // 2)
        if radius <= 0:
            self.fill_rect(x, y, width, height, color)
            return
        insets = _insets.get(radius)
        if insets is None:
            insets = _insets[radius] = _corner_insets(radius)
        for row in range(radius):
            inset = insets[row]
            self.hline(x + inset, y + row, width - 2 * inset, color)
            self.hline(x + inset, y + height - 1 - row, width - 2 * inset, color)
        self.fill_rect(x, y + radius, width, height - 2 * radius, color)

    def round_rect(self, x, y, width, height, radius, color=BLACK, thickness=1, inside=WHITE):
        """Outline a rounded rectangle, clearing its inside to the inside colour."""
        self.round_fill(x, y, width, height, radius, color)
        self.round_fill(
            x + thickness, y + thickness, width - 2 * thickness, height - 2 * thickness,
            max(0, radius - thickness), inside,
        )

    def invert(self, x, y, width, height, radius=0):
        """Swap black and white inside a rounded rectangle."""
        radius = min(radius, width // 2, height // 2)
        insets = ()
        if radius > 0:
            insets = _insets.get(radius)
            if insets is None:
                insets = _insets[radius] = _corner_insets(radius)
        buffer = self.buffer
        for column in range(max(0, x), min(WIDTH, x + width)):
            edge = min(column - x, x + width - 1 - column)
            # The corners are quarter circles, so a column's inset from the
            # top equals the row inset at the same distance from the side.
            inset = insets[edge] if edge < radius else 0
            top = max(0, y + inset)
            bottom = min(HEIGHT, y + height - inset)
            while top < bottom:
                end = min(bottom, (top & ~7) + 8)
                buffer[(top >> 3) * WIDTH + column] ^= ((1 << (end - top)) - 1) << (top & 7)
                top = end

    def dots(self, x, y, width, height, color=BLACK):
        """Fill an area with a dot on every even column of every even row."""
        for row in range(y + (y & 1), y + height, 2):
            for column in range(x + (x & 1), x + width, 2):
                self._frame.pixel(column, row, color)

    def text(self, font_name, x, baseline, value, color=BLACK, tracking=0, align=LEFT, max_width=None):
        """Draw text on a baseline and return its width."""
        face = font(font_name)
        value = printable(value)
        if max_width is not None:
            value = face.fit(value, max_width, tracking)
        width = face.width(value, tracking)
        if align == RIGHT:
            x -= width
        elif align == CENTER:
            x -= width // 2
        palette = _INK_ON_WHITE if color == BLACK else _INK_ON_BLACK
        key = 1 - color
        step = face.advance + tracking
        blit = self._frame.blit
        for character in value:
            glyph = face.glyph(character)
            if glyph is not None and glyph[0] is not None:
                buffer, glyph_width, glyph_height, offset_x, offset_y = glyph
                blit(buffer, x + offset_x, baseline - offset_y - glyph_height, key, palette)
            x += step
        return width

    def text_width(self, font_name, value, tracking=0):
        return font(font_name).width(printable(value), tracking)

    def icon(self, name, size, x, y, color=BLACK):
        offset = _icons.INDEX["%s/%d" % (name, size)]
        stride = (size + 7) // 8
        self.bitmap(memoryview(_icons.BITMAP)[offset:offset + stride * size], size, size, x, y, color)

    def bitmap(self, bitmap, width, height, x, y, color=BLACK):
        """Draw the set bits of a MONO_HLSB bitmap in color."""
        source = framebuf.FrameBuffer(bitmap, width, height, framebuf.MONO_HLSB)
        palette = _INK_ON_WHITE if color == BLACK else _INK_ON_BLACK
        self._frame.blit(source, x, y, 1 - color, palette)

    def to_panel(self):
        """Return the frame as the panel's 128x296 MONO_HLSB RAM image.

        A VLSB byte at (x, band) holds landscape pixels (x, 8*band .. 8*band+7),
        which are eight horizontally adjacent pixels of panel row x (mounted at
        180) or 295 - x (mounted at 0). At 0 degrees their order within the
        byte is also mirrored.
        """
        source = self.buffer
        panel = self._panel
        size = len(source)
        index = 0
        if self.rotation == 0:
            reverse = _REVERSED_BITS
            for x in range(WIDTH - 1, -1, -1):
                for offset in range(x, size, WIDTH):
                    panel[index] = reverse[source[offset]]
                    index += 1
        else:
            last_band = size - WIDTH
            for x in range(WIDTH):
                for offset in range(last_band + x, -1, -WIDTH):
                    panel[index] = source[offset]
                    index += 1
        return panel


def _reverse_bits(value):
    result = 0
    for _ in range(8):
        result = (result << 1) | (value & 1)
        value >>= 1
    return result


_REVERSED_BITS = bytes(_reverse_bits(value) for value in range(256))
