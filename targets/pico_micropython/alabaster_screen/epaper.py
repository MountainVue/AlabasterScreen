"""SSD1680 driver for the Waveshare Pico-CapTouch-ePaper-2.9 (128x296, B/W).

Command sequences follow Waveshare's Pico example for this panel; the partial
waveform is built from the same table with a stronger drive.
"""

try:
    import asyncio
except ImportError:
    import uasyncio as asyncio

from machine import Pin, SPI
import time

from .canvas import FRAME_BYTES, PANEL_HEIGHT, PANEL_WIDTH


# Partial refresh drives only the pixels that differ between the old and new
# RAM, so the panel never flashes. Waveshare's table drives them for 10 frames,
# which leaves the previous image faintly visible; repeating that drive and
# lengthening the settle pulse clears it at the cost of about half a second.
# These three numbers are the ones to tune on a real panel.
TRANSITION_FRAMES = 10
TRANSITION_PASSES = 3
SETTLE_FRAMES = 2

_BLACK_DRIVE = 0x40  # phase A at VSH1
_WHITE_DRIVE = 0x80  # phase A at VSL


def partial_waveform(transition_frames, transition_passes, settle_frames):
    """Build the 153-byte SSD1680 LUT for a two-group partial refresh.

    LUT0..LUT3 are chosen per pixel by its (old, new) colour: black to black,
    black to white, white to black and white to white. Group 0 moves changed
    pixels; group 1 settles every pixel at its final colour; group 2 rests at
    ground. (10, 1, 1) reproduces Waveshare's table exactly.
    """
    if not 1 <= transition_passes <= 256:
        raise ValueError("transition_passes must be 1-256")
    voltages = bytearray(5 * 12)
    for lut, (transition, settle) in enumerate((
        (0, _BLACK_DRIVE),
        (_WHITE_DRIVE, _WHITE_DRIVE),
        (_BLACK_DRIVE, _BLACK_DRIVE),
        (0, _WHITE_DRIVE),
    )):
        voltages[lut * 12] = transition
        voltages[lut * 12 + 1] = settle
    timing = bytearray(12 * 7)
    timing[0] = transition_frames
    timing[6] = transition_passes - 1
    timing[7] = settle_frames
    timing[14] = 1
    frame_rate = bytes((0x22,)) * 6
    gate_timing = bytes(3)
    return bytes(voltages) + bytes(timing) + frame_rate + gate_timing


_PARTIAL_WAVEFORM = partial_waveform(TRANSITION_FRAMES, TRANSITION_PASSES, SETTLE_FRAMES)

# Waveshare's Gray4 table for this panel (EPD_2in9_V2.c), which ends each
# pixel at one of four levels chosen by its bits in both RAMs. Its group 0
# whitens, group 1 flashes every pixel black then white for 30 frames each,
# and group 2 darkens light grey, dark grey and black for 2, 7 and 27 frames.
# Group 1 is the visible blink, and the partial clearing that runs first has
# already driven every pixel black then white, so its timing is zeroed here;
# group 0 only whitens pixels that are white already. The last six bytes set
# the end option, gate, source and VCOM voltages.
_GRAY_WAVEFORM = bytes((
    0x00, 0x60, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x20, 0x60, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x28, 0x60, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x2A, 0x60, 0x15, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x90, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x02, 0x00, 0x05, 0x14, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x02, 0x00, 0x05, 0x14, 0x00, 0x00,
)) + bytes(7 * 9) + bytes((
    0x24, 0x22, 0x22, 0x22, 0x23, 0x32, 0x00, 0x00, 0x00,
    0x22, 0x17, 0x41, 0xAE, 0x32, 0x28,
))

_DRIVER_OUTPUT = 0x01
_DEEP_SLEEP = 0x10
_DATA_ENTRY_MODE = 0x11
_SOFTWARE_RESET = 0x12
_MASTER_ACTIVATION = 0x20
_UPDATE_CONTROL_1 = 0x21
_UPDATE_CONTROL_2 = 0x22
_WRITE_RAM_NEW = 0x24
_WRITE_RAM_OLD = 0x26
_WRITE_WAVEFORM = 0x32
_OTP_OPTIONS = 0x37
_BORDER_WAVEFORM = 0x3C
_RAM_X_RANGE = 0x44
_RAM_Y_RANGE = 0x45
_RAM_X_COUNTER = 0x4E
_RAM_Y_COUNTER = 0x4F

_END_OPTION = 0x3F
_GATE_VOLTAGE = 0x03
_SOURCE_VOLTAGE = 0x04
_VCOM = 0x2C
_ANALOG_BLOCK = 0x74
_DIGITAL_BLOCK = 0x7E

_ENABLE_ANALOG = 0xC0
_PARTIAL_UPDATE = 0x0F
_GRAY_UPDATE = 0xC7

_LAST_ROW = PANEL_HEIGHT - 1
_LAST_COLUMN_BYTE = PANEL_WIDTH // 8 - 1


class EpaperDisplay:
    def __init__(self, busy_timeout_ms=15_000):
        self._busy_timeout_ms = busy_timeout_ms
        self._reset = Pin(12, Pin.OUT, value=1)
        self._busy = Pin(13, Pin.IN)
        self._cs = Pin(9, Pin.OUT, value=1)
        # SPI1's default MISO is GP8, which this board wires to DC. Claiming
        # GP8 as an output after the SPI init hands the pin back to DC.
        self._spi = SPI(1, baudrate=4_000_000, polarity=0, phase=0)
        self._dc = Pin(8, Pin.OUT, value=0)
        self._command_byte = bytearray(1)
        self._shown = bytearray(FRAME_BYTES)
        self._has_base = False

    async def show(self, frame, partial=False):
        """Display a 128x296 MONO_HLSB frame, in place or cleared.

        A partial refresh only changes pixels that differ from what the panel
        shows, so the first frame after start-up, an error or the grey idle
        image is always cleared first.
        """
        if partial and self._has_base:
            if len(frame) != FRAME_BYTES:
                raise ValueError("frame must be %d bytes" % FRAME_BYTES)
            await self._show_partial(frame)
        else:
            await self.show_cleared(frame)

    async def show_cleared(self, frame):
        """Display a frame and erase every trace of what the panel showed before.

        This replaces the controller's full refresh, which blinks the whole
        panel several times: every pixel is driven to black, then to white,
        then to the frame, each with the partial waveform, so the panel
        changes three times without flashing.
        """
        if len(frame) != FRAME_BYTES:
            raise ValueError("frame must be %d bytes" % FRAME_BYTES)
        await self._clear()
        await self._show_partial(frame)

    async def show_gray(self, ram_new, ram_old):
        """Display four grey levels, after the same quiet clearing.

        Each pixel's level comes from its bits in the two RAMs, as Waveshare's
        Gray4 table reads them: (old, new) (0, 0) white, (0, 1) light grey,
        (1, 0) dark grey, (1, 1) black. Afterwards neither RAM holds a 1-bit
        image, so the next frame is cleared rather than shown in place.
        """
        if len(ram_new) != FRAME_BYTES or len(ram_old) != FRAME_BYTES:
            raise ValueError("planes must be %d bytes" % FRAME_BYTES)
        await self._clear()
        self._has_base = False
        await self._initialize()
        self._send(_ANALOG_BLOCK, b"\x54")
        self._send(_DIGITAL_BLOCK, b"\x3b")
        self._send(_BORDER_WAVEFORM, b"\x00")
        self._send(_WRITE_WAVEFORM, _GRAY_WAVEFORM[:153])
        await self._wait_until_idle()
        self._send(_END_OPTION, _GRAY_WAVEFORM[153:154])
        self._send(_GATE_VOLTAGE, _GRAY_WAVEFORM[154:155])
        self._send(_SOURCE_VOLTAGE, _GRAY_WAVEFORM[155:158])
        self._send(_VCOM, _GRAY_WAVEFORM[158:159])
        await self._set_full_window()
        self._send(_WRITE_RAM_NEW, ram_new)
        self._send(_WRITE_RAM_OLD, ram_old)
        await self._update(_GRAY_UPDATE)

    async def _clear(self):
        """Drive every pixel black, then white, with the partial waveform."""
        await self._initialize()
        black = bytearray(FRAME_BYTES)
        white = bytearray(b"\xff" * FRAME_BYTES)
        # The reference is the opposite of the target, so every pixel is
        # driven whatever it actually shows.
        self._shown[:] = white
        await self._show_partial(black)
        await self._show_partial(white)

    def invalidate(self):
        """Clear the panel before the next frame."""
        self._has_base = False

    def sleep(self):
        self._send(_DEEP_SLEEP, b"\x01")
        self._has_base = False

    async def _show_partial(self, frame):
        self._reset(0)
        time.sleep_us(200)
        self._reset(1)
        self._send(_WRITE_WAVEFORM, _PARTIAL_WAVEFORM)
        await self._wait_until_idle()
        self._send(_OTP_OPTIONS, b"\x00\x00\x00\x00\x00\x40\x00\x00\x00\x00")
        self._send(_BORDER_WAVEFORM, b"\x80")
        await self._update(_ENABLE_ANALOG)
        await self._set_full_window()
        # The old RAM is the differential reference. Writing what the panel
        # actually shows, rather than trusting the controller's copy across
        # the reset above, keeps unchanged pixels from being driven.
        self._send(_WRITE_RAM_OLD, self._shown)
        await self._set_full_window()
        self._send(_WRITE_RAM_NEW, frame)
        self._has_base = False
        await self._update(_PARTIAL_UPDATE)
        self._shown[:] = frame
        self._has_base = True

    async def _initialize(self):
        self._reset(1)
        time.sleep_ms(50)
        self._reset(0)
        time.sleep_ms(2)
        self._reset(1)
        time.sleep_ms(50)
        await self._wait_until_idle()
        self._send(_SOFTWARE_RESET)
        await self._wait_until_idle()
        self._send(_DRIVER_OUTPUT, bytes((_LAST_ROW & 0xFF, _LAST_ROW >> 8, 0x00)))
        self._send(_DATA_ENTRY_MODE, b"\x03")
        self._send(_UPDATE_CONTROL_1, b"\x00\x80")
        await self._set_full_window()

    async def _set_full_window(self):
        self._send(_RAM_X_RANGE, bytes((0, _LAST_COLUMN_BYTE)))
        self._send(_RAM_Y_RANGE, bytes((0, 0, _LAST_ROW & 0xFF, _LAST_ROW >> 8)))
        self._send(_RAM_X_COUNTER, b"\x00")
        self._send(_RAM_Y_COUNTER, b"\x00\x00")
        await self._wait_until_idle()

    async def _update(self, sequence):
        self._send(_UPDATE_CONTROL_2, bytes((sequence,)))
        self._send(_MASTER_ACTIVATION)
        await self._wait_until_idle()

    def _send(self, command, data=None):
        self._command_byte[0] = command
        self._cs(0)
        self._dc(0)
        self._spi.write(self._command_byte)
        if data:
            self._dc(1)
            self._spi.write(data)
        self._cs(1)

    async def _wait_until_idle(self):
        # A refresh holds BUSY for up to about three seconds; yield rather than
        # stall touch input and the Moonraker connection for that long.
        started = time.ticks_ms()
        while self._busy():
            if time.ticks_diff(time.ticks_ms(), started) > self._busy_timeout_ms:
                raise OSError("e-paper BUSY timeout")
            await asyncio.sleep_ms(10)
