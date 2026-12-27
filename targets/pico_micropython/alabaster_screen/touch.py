"""ICNT86 capacitive touch on the Waveshare 2.9-inch Pico board, and gestures."""

try:
    import asyncio
except ImportError:
    import uasyncio as asyncio

from machine import I2C, Pin
import time

from .canvas import HEIGHT, WIDTH


_ADDRESS = 0x48
_VERSION = 0x000A
_POINT_COUNT = 0x1001
_FIRST_POINT = 0x1002
_POINT_BYTES = 7
_MAX_POINTS = 5

_SDA = 6
_SCL = 7

INITIALIZE_ATTEMPTS = 3
# Waveshare waits 100 ms after a reset; the controller sometimes needs longer.
STARTUP_MS = 1_000
STARTUP_POLL_MS = 50
# INT stays low until a report is cleared, so an edge that came before the
# interrupt was armed never comes again. Checking the level this often
# recovers from that instead of leaving touch dead until the next boot.
LEVEL_CHECK_MS = 250
# A touch ends when the controller reports no points, or after this long
# without any report.
RELEASE_MS = 150
SWIPE_MIN_DISTANCE = 40
TAP_SLOP = 15

TAP = "tap"
SWIPE = "swipe"
SCROLL = "scroll"


class TouchController:
    def __init__(self, rotation=0):
        if rotation not in (0, 180):
            raise ValueError("rotation must be 0 or 180")
        self._rotation = rotation
        self._reset = Pin(16, Pin.OUT, value=1)
        # Left floating through the reset, as in Waveshare's example: some
        # touch controllers read INT while they start.
        self._interrupt = Pin(17, Pin.IN)
        self._i2c = self._open_bus()
        self._register = bytearray(2)
        self._count = bytearray(1)
        self._point = bytearray(_POINT_BYTES)
        self._report = asyncio.ThreadSafeFlag()

    def initialize(self):
        for attempt in range(1, INITIALIZE_ATTEMPTS + 1):
            for level in (1, 0, 1):
                self._reset(level)
                time.sleep_ms(100)
            found = []
            for _ in range(STARTUP_MS // STARTUP_POLL_MS):
                found = self._i2c.scan()
                if _ADDRESS in found:
                    break
                time.sleep_ms(STARTUP_POLL_MS)
            if _ADDRESS in found:
                break
            print("touch controller not answering, attempt %d: bus found %s, %s" % (
                attempt, [hex(address) for address in found] or "nothing", self._recover_bus(),
            ))
        else:
            raise OSError("touch controller 0x48 not found")
        version = bytearray(4)
        self._read(_VERSION, version)
        print("touch controller version", bytes(version))
        self._interrupt.init(Pin.IN, Pin.PULL_UP)
        # INT falls when a report is ready. Sampling its level between other
        # work misses reports (Waveshare's example samples in a tight loop),
        # so the edge is latched instead.
        self._interrupt.irq(lambda _pin: self._report.set(), Pin.IRQ_FALLING)
        # Release a report the controller raised before the interrupt was armed.
        self._write(_POINT_COUNT, 0)

    def _open_bus(self):
        return I2C(1, scl=Pin(_SCL), sda=Pin(_SDA), freq=100_000)

    def _recover_bus(self):
        """Free a bus a cut-off transfer left with SDA held low; describe what was found.

        A soft reboot can stop the Pico in the middle of a read, and the
        controller then holds SDA low waiting for clocks that never come.
        Up to nine clocks let it finish the byte, and a STOP ends the transfer.
        """
        sda = Pin(_SDA, Pin.OPEN_DRAIN, value=1)
        scl = Pin(_SCL, Pin.OPEN_DRAIN, value=1)
        time.sleep_us(10)
        lines = "SDA %s, SCL %s" % ("high" if sda() else "low", "high" if scl() else "low")
        clocks = 0
        while not sda() and clocks < 9:
            scl(0)
            time.sleep_us(10)
            scl(1)
            time.sleep_us(10)
            clocks += 1
        sda(0)
        time.sleep_us(10)
        sda(1)
        time.sleep_us(10)
        self._i2c = self._open_bus()
        if clocks:
            lines += ", released after %d clocks" % clocks if sda() else ", still held low"
        return lines

    async def wait_for_report(self, timeout_ms=None):
        """Wait until the controller signals a report; False on timeout."""
        waited = 0
        while True:
            if not self._interrupt():
                # Pending, whether or not its edge was latched. The pause
                # yields, and paces reads while INT is held low.
                await asyncio.sleep_ms(10)
                return True
            step = LEVEL_CHECK_MS if timeout_ms is None else min(LEVEL_CHECK_MS, timeout_ms - waited)
            if step <= 0:
                return False
            try:
                await asyncio.wait_for_ms(self._report.wait(), step)
                return True
            except asyncio.TimeoutError:
                waited += step

    def read(self):
        """Return the first touch point in canvas coordinates, or None if none is down."""
        self._read(_POINT_COUNT, self._count)
        count = self._count[0]
        if 1 <= count <= _MAX_POINTS:
            self._read(_FIRST_POINT, self._point)
        self._write(_POINT_COUNT, 0)
        if not 1 <= count <= _MAX_POINTS:
            return None
        point = self._point
        return to_canvas((point[2] << 8) | point[1], (point[4] << 8) | point[3], self._rotation)

    def _read(self, register, into):
        self._register[0] = register >> 8
        self._register[1] = register & 0xFF
        self._i2c.writeto(_ADDRESS, self._register)
        self._i2c.readfrom_into(_ADDRESS, into)

    def _write(self, register, value):
        self._i2c.writeto(_ADDRESS, bytes((register >> 8, register & 0xFF, value)))


def to_canvas(raw_x, raw_y, rotation):
    """Map controller coordinates to the landscape canvas, or None if off-panel."""
    # Waveshare's example maps a report to portrait panel coordinates as
    # (127 - raw_y, raw_x); the canvas rotation is then applied on top.
    panel_x = HEIGHT - 1 - raw_y
    panel_y = raw_x
    if not (0 <= panel_x < HEIGHT and 0 <= panel_y < WIDTH):
        return None
    if rotation == 0:
        return WIDTH - 1 - panel_y, panel_x
    return panel_y, HEIGHT - 1 - panel_x


class Gesture:
    """Accumulates the points of one touch and classifies it on release."""

    def __init__(self):
        self.start = None
        self.end = None

    def add(self, point):
        if self.start is None:
            self.start = point
        self.end = point

    def classify(self):
        """Return (TAP, (x, y)), (SWIPE, step), (SCROLL, step) or None for an unclear touch.

        A swipe's step is 1 when the finger moved left (show the next page)
        and -1 when it moved right, as on a phone; a scroll's step is 1 when
        it moved up (show what is further down).
        """
        if self.start is None:
            return None
        dx = self.end[0] - self.start[0]
        dy = self.end[1] - self.start[1]
        if abs(dx) >= SWIPE_MIN_DISTANCE and abs(dx) > 2 * abs(dy):
            return SWIPE, 1 if dx < 0 else -1
        if abs(dy) >= SWIPE_MIN_DISTANCE and abs(dy) > 2 * abs(dx):
            return SCROLL, 1 if dy < 0 else -1
        if abs(dx) <= TAP_SLOP and abs(dy) <= TAP_SLOP:
            return TAP, self.start
        return None
