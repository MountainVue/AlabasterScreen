"""Drawing pieces shared by the Glance and Console screens."""

from .canvas import BLACK, HEIGHT, LEFT, STOCK, WHITE, font

S12 = STOCK
B12 = STOCK
B14 = "700_14"
B16 = "700_16"
B18 = "700_18"
B20 = "700_20"
B24 = "700_24"
B30 = "700_30"
B36 = "700_36"
B48 = "700_48"
B60 = "700_60"

MARGIN = 6
RAIL_WIDTH = 34
RAIL_ICONS = ("gauge", "flame", "menu", "gear")


def chip(c, right, y, text, filled=True, dashed=False):
    """A 14 px state chip right-aligned at right; returns its left edge.

    Filled means active, an outline means calm, a dashed outline means stale.
    """
    width = c.text_width(B12, text) + 12
    x = right - width
    if filled:
        c.round_fill(x, y, width, 14, 3)
        c.text(B12, x + 6, y + 11, text, WHITE)
    else:
        c.round_rect(x, y, width, 14, 3)
        if dashed:
            _dash(c, x, y, width, 14)
        c.text(B12, x + 6, y + 11, text, BLACK)
    return x


def _dash(c, x, y, width, height):
    for column in range(x + 5, x + width - 1, 4):
        c.set_pixel(column, y, WHITE)
        c.set_pixel(column, y + height - 1, WHITE)


def label(c, x, baseline, text, color=BLACK, align=LEFT):
    """An uppercase caption in the built-in font."""
    return c.text(S12, x, baseline, text.upper(), color, align=align)


def bar(c, x, y, width, height, fraction):
    c.round_rect(x, y, width, height, height // 2)
    filled = int((width - 4) * max(0.0, min(1.0, fraction)))
    if filled > 0:
        c.round_fill(x + 2, y + 2, max(filled, height - 4), height - 4, (height - 4) // 2)


def stat(c, x, baseline, icon, text, name=B14, size=12):
    """An icon and a value; returns the width drawn."""
    c.icon(icon, size, x, baseline - size + 1)
    return size + 4 + c.text(name, x + size + 4, baseline, text)


def big_temperature(c, name, x, baseline, value, color=BLACK):
    """A large reading whose degree sign hugs the digits instead of filling a cell."""
    width = c.text(name, x, baseline, value, color, tracking=-1)
    raise_by = font(name).digit_height - font(B16).digit_height
    c.text(B16, x + width - 2, baseline - raise_by, "°", color)
    return width + font(B16).advance - 4


def button(c, x, y, width, height, icon, text, filled=False, enabled=True, name=B14):
    if filled:
        c.round_fill(x, y, width, height, 5)
    elif enabled:
        c.round_rect(x, y, width, height, 5, thickness=2)
    else:
        c.round_rect(x, y, width, height, 5)
        _dash(c, x, y, width, height)
    color = WHITE if filled else BLACK
    text_width = c.text_width(name, text)
    total = (20 if icon else 0) + text_width
    cursor = x + (width - total) // 2
    baseline = y + height // 2 + font(name).digit_height // 2
    if icon:
        c.icon(icon, 14, cursor, baseline - 12, color)
        cursor += 20
    c.text(name, cursor, baseline, text, color)



def pressed(c, x, y, width, height, radius):
    """Show a control as pressed by inverting it inside its 2 px outline.

    The outline stays, so an outlined control looks filled and a filled one
    looks outlined, rather than losing its edge.
    """
    c.invert(x + 2, y + 2, width - 4, height - 4, max(0, radius - 2))


def tile(c, x, y, width, height, icon, title, value, on=False, enabled=True, info=False):
    """A Machine-page tile: filled when on, outlined as an action, thin when it only reports."""
    if on:
        c.round_fill(x, y, width, height, 6)
    elif info or not enabled:
        c.round_rect(x, y, width, height, 6)
        if not enabled:
            _dash(c, x, y, width, height)
    else:
        c.round_rect(x, y, width, height, 6, thickness=2)
    color = WHITE if on else BLACK
    c.icon(icon, 16, x + 8, y + 8, color)
    label(c, x + 8, y + 35, title, color)
    c.text(B12, x + 8, y + 46, value, color, max_width=width - 12)


def rail(c, selected):
    c.fill_rect(0, 0, RAIL_WIDTH, HEIGHT)
    for index, icon in enumerate(RAIL_ICONS):
        y = index * 32
        if index == selected:
            c.round_fill(4, y + 3, 26, 26, 5, WHITE)
            c.icon(icon, 16, 9, y + 8, BLACK)
        else:
            c.icon(icon, 16, 9, y + 8, WHITE)


def page_dots(c, count, current, right, y):
    for index in range(count):
        x = right - (count - index) * 7
        if index == current:
            c.fill_rect(x, y - 1, 4, 3)
        else:
            c.set_pixel(x + 1, y)
            c.set_pixel(x + 2, y)


def dotted_frame(c, x, y, width, height):
    """The stale motif: a dotted band around last-known data."""
    c.dots(x, y, width, height)
    c.fill_rect(x + 3, y + 3, width - 6, height - 6, WHITE)


def wrap(text, max_chars, max_lines):
    """Break text into at most max_lines lines; an ellipsis marks anything cut."""
    lines = []
    current = ""
    for word in text.split():
        candidate = word if not current else current + " " + word
        if len(candidate) <= max_chars:
            current = candidate
            continue
        lines.append(current or word[:max_chars])
        current = word[:max_chars] if current else ""
    if current:
        lines.append(current)
    if len(lines) > max_lines:
        lines = lines[:max_lines]
        lines[-1] = lines[-1][: max_chars - 1] + "…"
    return lines


def join(parts, name, max_width, c):
    """Join the parts that fit with " · ", dropping from the end."""
    parts = [part for part in parts if part]
    while parts:
        text = " · ".join(parts)
        if c.text_width(name, text) <= max_width:
            return text
        parts.pop()
    return ""
