"""The three push buttons on the Waveshare Pico-CapTouch-ePaper-2.9 board."""

try:
    import asyncio
except ImportError:
    import uasyncio as asyncio

from machine import Pin

# KEY0, KEY1 and KEY2 in Waveshare's pin map: previous, next, confirm.
PREVIOUS = 0
NEXT = 1
CONFIRM = 2
_PINS = (2, 3, 15)
DEBOUNCE_MS = 40


class Keys:
    def __init__(self):
        self._pins = [Pin(number, Pin.IN, Pin.PULL_UP) for number in _PINS]
        self._pressed = asyncio.ThreadSafeFlag()
        for pin in self._pins:
            pin.irq(lambda _pin: self._pressed.set(), Pin.IRQ_FALLING)

    async def next_press(self):
        """Wait for a key to go down and return its index."""
        while True:
            await self._pressed.wait()
            await asyncio.sleep_ms(DEBOUNCE_MS)
            for index, pin in enumerate(self._pins):
                if pin() == 0:
                    while pin() == 0:
                        await asyncio.sleep_ms(20)
                    return index
