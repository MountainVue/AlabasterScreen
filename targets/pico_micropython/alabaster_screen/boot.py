"""The boot screen: the Alabaster mark and name, the version and what the Pico is doing.

It imports nothing beyond the canvas, so it can be on the panel before the rest
of the firmware and its fonts have loaded.
"""

import time

from . import __version__, splash
from .canvas import RIGHT, STOCK, WIDTH

BOOT = "boot"

JOINING_WIFI = "Joining Wi-Fi"
FINDING_PRINTER = "Finding the printer"
WAITING_FOR_KLIPPER = "Waiting for Klipper"
RESTARTED = "Restarted after error"

MIN_MS = 3_000
# Past this the regular screens say better what is still missing, such as a
# Klipper that stays in startup.
MAX_MS = 30_000

_MARK_X = 10
_MARK_Y = 16
_TEXT_X = 119
_TEXT_RIGHT = WIDTH - 8


class BootScreen:
    def __init__(self, canvas, restarted=False):
        self.canvas = canvas
        self.restarted = restarted
        self.shown_ms = None

    def first_status(self):
        return RESTARTED if self.restarted else JOINING_WIFI

    def status(self, printer):
        link = printer.link
        if not link.device_address:
            return self.first_status()
        if not link.connected:
            return FINDING_PRINTER
        return WAITING_FOR_KLIPPER

    def finished(self, printer, failed, now_ms):
        """Whether the printer's own screens should take over.

        Not before the boot screen has been visible for MIN_MS; then once the
        printer's state has arrived, Klipper reports an error, or connecting
        failed, so the screen that explains the failure is not held back.
        """
        if self.shown_ms is None:
            return False
        shown_for = time.ticks_diff(now_ms, self.shown_ms)
        if shown_for < MIN_MS:
            return False
        if failed or shown_for >= MAX_MS:
            return True
        link = printer.link
        if link.klippy in ("shutdown", "error"):
            return True
        return link.klippy == "ready" and printer.job.state != "unknown"

    def deadlines(self):
        if self.shown_ms is None:
            return ()
        return time.ticks_add(self.shown_ms, MIN_MS), time.ticks_add(self.shown_ms, MAX_MS)

    def draw(self, status):
        c = self.canvas
        c.clear()
        c.bitmap(splash.MARK, splash.MARK_SIZE, splash.MARK_SIZE, _MARK_X, _MARK_Y)
        c.bitmap(splash.NAME, splash.NAME_WIDTH, splash.NAME_HEIGHT,
                 _TEXT_X - 1 + splash.NAME_LEFT, 62 - splash.NAME_BASELINE)
        c.text(STOCK, _TEXT_X, 80, "SCREEN")
        c.text(STOCK, _TEXT_RIGHT, 80, "v" + __version__, align=RIGHT)
        c.hline(_TEXT_X, 92, _TEXT_RIGHT - _TEXT_X)
        c.text(STOCK, _TEXT_X, 108, status, max_width=_TEXT_RIGHT - _TEXT_X)
