"""CPython stand-ins for the MicroPython modules the Pico target imports.

install() must run before anything from alabaster_screen is imported.
"""

import pathlib
import sys
import time
import types

from petme128 import FONT

TARGET = pathlib.Path(__file__).resolve().parents[1] / "targets" / "pico_micropython"


class FakeFrameBuffer:
    """framebuf.FrameBuffer for MONO_VLSB and MONO_HLSB, including blit with key and palette."""

    def __init__(self, buffer, width, height, pixel_format):
        self.buffer = buffer
        self.width = width
        self.height = height
        self.pixel_format = pixel_format

    def _locate(self, x, y):
        if self.pixel_format == MONO_VLSB:
            return (y >> 3) * self.width + x, 1 << (y & 7)
        # MicroPython's MONO_HLSB puts the leftmost pixel in bit 7.
        return y * ((self.width + 7) // 8) + (x >> 3), 0x80 >> (x & 7)

    def pixel(self, x, y, color=None):
        if not (0 <= x < self.width and 0 <= y < self.height):
            return None
        index, mask = self._locate(x, y)
        if color is None:
            return 1 if self.buffer[index] & mask else 0
        if color:
            self.buffer[index] |= mask
        else:
            self.buffer[index] &= ~mask & 0xFF
        return None

    def fill(self, color):
        value = 0xFF if color else 0x00
        for index in range(len(self.buffer)):
            self.buffer[index] = value

    def fill_rect(self, x, y, width, height, color):
        for row in range(max(0, y), min(self.height, y + height)):
            for column in range(max(0, x), min(self.width, x + width)):
                self.pixel(column, row, color)

    def hline(self, x, y, width, color):
        self.fill_rect(x, y, width, 1, color)

    def vline(self, x, y, height, color):
        self.fill_rect(x, y, 1, height, color)

    def rect(self, x, y, width, height, color):
        self.hline(x, y, width, color)
        self.hline(x, y + height - 1, width, color)
        self.vline(x, y, height, color)
        self.vline(x + width - 1, y, height, color)

    def text(self, value, x, y, color=1):
        """framebuf's built-in 8x8 font, pixel for pixel."""
        for index, character in enumerate(value):
            code = ord(character)
            if code < 32 or code > 127:
                code = 127
            for column in range(8):
                bits = FONT[(code - 32) * 8 + column]
                for row in range(8):
                    if bits >> row & 1:
                        self.pixel(x + index * 8 + column, y + row, color)

    def blit(self, source, x, y, key=-1, palette=None):
        for sy in range(source.height):
            for sx in range(source.width):
                color = source.pixel(sx, sy)
                if palette is not None:
                    color = palette.pixel(color, 0)
                if color != key:
                    self.pixel(x + sx, y + sy, color)


MONO_VLSB = 0
MONO_HLSB = 3


class FakePin:
    OUT = 1
    IN = 0
    PULL_UP = 1
    OPEN_DRAIN = 2
    IRQ_FALLING = 4

    def __init__(self, pin_id, mode=None, pull=None, value=0):
        self.id = pin_id
        self.level = value
        self.history = []

    def __call__(self, level=None):
        if level is None:
            return self.level
        self.level = level
        self.history.append(level)
        return None

    def value(self, level=None):
        return self(level)

    def init(self, mode=None, pull=None, value=None):
        self.pull = pull

    def irq(self, handler, trigger):
        self.handler = handler


class FakeI2c:
    """machine.I2C with an ICNT86 at 0x48 whose registers are a dict."""

    def __init__(self, *args, **kwargs):
        self.devices = [0x48]
        self.registers = {}
        self.writes = []
        self._selected = 0

    def scan(self):
        return list(self.devices)

    def writeto(self, address, data):
        data = bytes(data)
        self._selected = data[0] << 8 | data[1]
        if len(data) > 2:
            self.writes.append((self._selected, data[2:]))
            self.registers[self._selected] = data[2:]

    def readfrom_into(self, address, into):
        value = self.registers.get(self._selected, b"")
        for index in range(len(into)):
            into[index] = value[index] if index < len(value) else 0


class FakeThreadSafeFlag:
    def __init__(self):
        self._event = None

    def _get(self):
        if self._event is None:
            import asyncio

            self._event = asyncio.Event()
        return self._event

    def set(self):
        self._get().set()

    async def wait(self):
        await self._get().wait()
        self._get().clear()


class FakeSpi:
    def __init__(self, *args, **kwargs):
        self.writes = []

    def write(self, data):
        self.writes.append(bytes(data))


def install():
    framebuf = types.ModuleType("framebuf")
    framebuf.MONO_VLSB = MONO_VLSB
    framebuf.MONO_HLSB = MONO_HLSB
    framebuf.FrameBuffer = FakeFrameBuffer
    machine = types.ModuleType("machine")
    machine.Pin = FakePin
    machine.SPI = FakeSpi
    machine.I2C = FakeI2c
    import asyncio

    if not hasattr(asyncio, "ThreadSafeFlag"):
        asyncio.ThreadSafeFlag = FakeThreadSafeFlag
        asyncio.sleep_ms = lambda ms: asyncio.sleep(ms / 1000)
        asyncio.wait_for_ms = lambda awaitable, ms: asyncio.wait_for(awaitable, ms / 1000)
    sys.modules.setdefault("framebuf", framebuf)
    sys.modules.setdefault("machine", machine)
    for name, function in {
        "ticks_ms": lambda: int(time.monotonic() * 1000),
        "ticks_diff": lambda new, old: new - old,
        "ticks_add": lambda ticks, delta: ticks + delta,
        "sleep_ms": lambda ms: None,
        "sleep_us": lambda us: None,
    }.items():
        if not hasattr(time, name):
            setattr(time, name, function)
    if str(TARGET) not in sys.path:
        sys.path.insert(0, str(TARGET))
