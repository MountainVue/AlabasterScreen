"""Wires the panel, inputs, clock and Moonraker session together and keeps them running."""

try:
    import asyncio
except ImportError:
    import uasyncio as asyncio

import time

from . import derive
from .boot import BOOT
from .keys import CONFIRM
from .moonraker import MoonrakerSession
from .touch import RELEASE_MS, Gesture
from .widgets import pressed

DISPLAY_RETRY_S = 5
WIFI_TIMEOUT_MS = 30_000
MAX_BACKOFF_S = 30
NTP_RETRY_S = 60
NTP_RESYNC_S = 6 * 3600
RSSI_INTERVAL_S = 60
# Someone touched the panel this recently: refresh readings faster and hold
# off the residue cleanup.
INTERACTION_WINDOW_MS = 30_000
CLEANUP_IDLE_MS = 60_000
# Partial refreshes leave a little residue each; this many, or this long since
# the panel was last cleared, earns one clearing of the same image.
CLEANUP_AFTER_PARTIALS = 20
CLEANUP_AFTER_MS = 30 * 60_000


class AlabasterScreen:
    def __init__(self, settings, printer, clock, canvas, ui, display, touch, keys, wlan, led=None, boot=None):
        self._settings = settings
        self._printer = printer
        self._clock = clock
        self._canvas = canvas
        self._ui = ui
        self._display = display
        self._touch = touch
        self._keys = keys
        self._wlan = wlan
        self._led = led
        self._boot = boot
        self._connection_failed = False
        self._session = None
        self._wake = asyncio.Event()
        self._immediate = True
        self._event_key = None
        self._shown = bytearray(len(canvas.buffer))
        self._shown_key = None
        self._shown_alert = False
        self._shown_once = False
        self._last_render_ms = None
        self._last_clear_ms = None
        self._partials = 0
        self._last_touch_ms = None
        self._pressed = None
        # The idle screen: asked for, on the panel, and the clean refresh that
        # must follow it, since the grey image leaves no 1-bit reference.
        self._idle = False
        self._idle_shown = False
        self._clear_next = False
        self._wifi_up = asyncio.Event()

    async def run(self):
        tasks = [self._display_loop(), self._network_loop(), self._clock_loop()]
        if self._touch is not None:
            try:
                self._touch.initialize()
                tasks.append(self._touch_loop())
            except OSError as error:
                print("touch disabled:", error)
        if self._keys is not None:
            tasks.append(self._key_loop())
        await asyncio.gather(*tasks)

    def boot_shown(self):
        """The boot screen is already on the panel, drawn before the app was built."""
        self._shown[:] = self._canvas.buffer
        self._shown_key, self._shown_alert, self._shown_once = BOOT, False, True
        self._last_clear_ms = time.ticks_ms()

    def data_changed(self):
        """Called after every state change; events refresh at once, readings on the next tick."""
        key = self._printer.event_key()
        if key != self._event_key:
            self._event_key = key
            if self._idle:
                self._leave_idle()
            self.refresh_now()

    def refresh_now(self):
        self._immediate = True
        self._wake.set()

    def act(self, command, description):
        """Run a Console command; a failure is shown, never retried on its own."""
        session = self._session

        async def run():
            try:
                if session is None or not session.ready:
                    raise OSError("printer not connected")
                await command(session)
            except Exception as error:
                self._ui.notify("%s failed: %s" % (description, error), time.ticks_ms())
                self.refresh_now()

        asyncio.create_task(run())

    def handle_gesture(self, gesture):
        # Behind the boot screen lie controls nobody can see, such as Pause.
        if gesture is None or self._boot is not None:
            return
        now = time.ticks_ms()
        self._last_touch_ms = now
        print("touch:", gesture[0], gesture[1])
        if self._idle:
            self._leave_idle()
            return
        changed = self._ui.handle_gesture(gesture, self._printer, now)
        self._take_pressed()
        if changed:
            self.refresh_now()

    def handle_key(self, key):
        if self._boot is not None:
            return
        now = time.ticks_ms()
        self._last_touch_ms = now
        if self._idle:
            self._leave_idle()
            return
        changed = self._ui.handle_key(key, self._printer, now)
        self._take_pressed()
        if changed:
            self.refresh_now()
        elif key == CONFIRM:
            self._idle = True
            self._idle_shown = False
            self.refresh_now()

    def _leave_idle(self):
        self._idle = False
        if self._idle_shown:
            self._idle_shown = False
            self._clear_next = True
        self.refresh_now()

    def _take_pressed(self):
        pressed = self._ui.take_pressed()
        if pressed is not None:
            self._pressed = pressed
            self.refresh_now()

    # Display

    async def _display_loop(self):
        while True:
            wait_ms = self._next_refresh_in_ms(time.ticks_ms())
            if wait_ms is None or wait_ms > 0:
                try:
                    await asyncio.wait_for(self._wake.wait(), None if wait_ms is None else wait_ms / 1000)
                except asyncio.TimeoutError:
                    pass
                self._wake.clear()
                continue
            await self._refresh(time.ticks_ms())

    def _interacting(self, now):
        return self._last_touch_ms is not None and time.ticks_diff(now, self._last_touch_ms) < INTERACTION_WINDOW_MS

    def _cleanup_due(self, now):
        if self._partials == 0 or self._last_clear_ms is None:
            return False
        if self._last_touch_ms is not None and time.ticks_diff(now, self._last_touch_ms) < CLEANUP_IDLE_MS:
            return False
        return (
            self._partials >= CLEANUP_AFTER_PARTIALS
            or time.ticks_diff(now, self._last_clear_ms) >= CLEANUP_AFTER_MS
        )

    def _next_refresh_in_ms(self, now):
        """Milliseconds until something is due, or None when only an event can make it so."""
        if self._idle:
            return None if self._idle_shown else 0
        if self._immediate or self._last_render_ms is None or self._cleanup_due(now):
            return 0
        deadlines = [
            time.ticks_add(self._last_render_ms, self._ui.reading_interval_ms(self._interacting(now))),
            self._ui.wake_at_ms(),
        ]
        link = self._printer.link
        if not link.connected and link.last_message_ms is not None:
            deadlines.append(time.ticks_add(link.last_message_ms, derive.OFFLINE_AFTER_MS))
        if self._boot is not None:
            deadlines.extend(self._boot.deadlines())
        if self._partials:
            if self._last_touch_ms is not None:
                deadlines.append(time.ticks_add(self._last_touch_ms, CLEANUP_IDLE_MS))
            deadlines.append(time.ticks_add(self._last_clear_ms, CLEANUP_AFTER_MS))
        # A deadline that passed since the last render is due now; one that
        # passed before it was already handled by that render.
        waits = []
        for deadline in deadlines:
            if deadline is None or time.ticks_diff(deadline, self._last_render_ms) <= 0:
                continue
            waits.append(max(0, time.ticks_diff(deadline, now)))
        return min(waits) if waits else None

    async def _show_press(self):
        """Invert the pressed control on what the panel shows, before the result replaces it."""
        shape, self._pressed = self._pressed, None
        canvas = self._canvas
        canvas.buffer[:] = self._shown
        pressed(canvas, *shape)
        try:
            await self._display.show(canvas.to_panel(), partial=True)
        except OSError as error:
            print("display refresh failed:", error)
            return
        self._shown[:] = canvas.buffer
        self._partials += 1

    async def _show_idle(self):
        from . import idle

        canvas = self._canvas
        try:
            plane_new, plane_old = idle.planes(self._settings.idle_image)
            canvas.buffer[:] = plane_new
            ram_new = bytes(canvas.to_panel())
            canvas.buffer[:] = plane_old
            ram_old = bytes(canvas.to_panel())
            await self._display.show_gray(ram_new, ram_old)
        except (OSError, ValueError) as error:
            print("idle screen failed:", error)
            self._display.invalidate()
            self._idle = False
            self._clear_next = True
            self.refresh_now()
            return
        self._idle_shown = True

    async def _refresh(self, now):
        self._immediate = False
        if self._idle:
            if not self._idle_shown:
                await self._show_idle()
            return
        if self._pressed is not None and self._shown_once:
            await self._show_press()
        self._last_render_ms = now
        self._event_key = self._printer.event_key()
        boot = self._boot
        if boot is not None and boot.finished(self._printer, self._connection_failed, now):
            boot = self._boot = None
        if boot is not None:
            boot.draw(boot.status(self._printer))
            key, alert = BOOT, False
        else:
            key, alert = self._ui.render(self._printer, now)
        cleanup = self._cleanup_due(now)
        if self._canvas.buffer == self._shown and not cleanup and not self._clear_next:
            return
        # In place by default. Cleared (black, white, then the image) where the
        # whole image inverts or leaves an alert, after the grey idle image,
        # and for the periodic cleanup.
        clear = (
            self._clear_next or not self._shown_once or cleanup
            or alert != self._shown_alert or (alert and key != self._shown_key)
        )
        try:
            await self._display.show(self._canvas.to_panel(), partial=not clear)
        except OSError as error:
            print("display refresh failed:", error)
            self._display.invalidate()
            self._shown_once = False
            await asyncio.sleep(DISPLAY_RETRY_S)
            self.refresh_now()
            return
        self._shown[:] = self._canvas.buffer
        self._shown_key, self._shown_alert, self._shown_once = key, alert, True
        if boot is not None and boot.shown_ms is None:
            boot.shown_ms = time.ticks_ms()
        self._clear_next = False
        if clear:
            self._partials = 0
            self._last_clear_ms = time.ticks_ms()
        else:
            self._partials += 1

    # Inputs

    async def _touch_loop(self):
        while True:
            await self._touch.wait_for_report()
            gesture = Gesture()
            try:
                while True:
                    point = self._touch.read()
                    if point is None:
                        break
                    gesture.add(point)
                    if not await self._touch.wait_for_report(RELEASE_MS):
                        break
            except OSError as error:
                print("touch read failed:", error)
                await asyncio.sleep_ms(500)
                continue
            self.handle_gesture(gesture.classify())

    async def _key_loop(self):
        while True:
            self.handle_key(await self._keys.next_press())

    # Network and clock

    async def _network_loop(self):
        backoff_s = 1
        settings = self._settings
        while True:
            session = None
            try:
                await self._join_wifi()
                session = MoonrakerSession(
                    settings.moonraker_host,
                    settings.moonraker_port,
                    settings.moonraker_api_key,
                    self._printer,
                    self._clock,
                    self.data_changed,
                    sample_host=settings.role == "console",
                )
                self._session = session
                await session.run()
            except Exception as error:
                print("Moonraker session ended:", repr(error))
                if self._boot is not None:
                    self._connection_failed = True
                    self.refresh_now()
            self._session = None
            self.data_changed()
            if session is not None and session.identified:
                backoff_s = 1
            await asyncio.sleep(backoff_s)
            backoff_s = min(backoff_s * 2, MAX_BACKOFF_S)

    async def _join_wifi(self):
        wlan = self._wlan
        if not wlan.isconnected():
            self._wifi_up.clear()
            wlan.active(True)
            wlan.connect(self._settings.wifi_ssid, self._settings.wifi_password)
            started = time.ticks_ms()
            while not wlan.isconnected():
                status = wlan.status()
                # Negative statuses are final: wrong password, no network, failure.
                if status < 0 or time.ticks_diff(time.ticks_ms(), started) > WIFI_TIMEOUT_MS:
                    wlan.disconnect()
                    raise OSError("Wi-Fi connection failed, status %d" % status)
                if self._led:
                    self._led.toggle()
                await asyncio.sleep_ms(500)
        if self._led:
            self._led.on()
        address = wlan.ifconfig()[0]
        link = self._printer.link
        if address != link.device_address:
            link.device_address = address
            print("Wi-Fi connected on", address)
            self.refresh_now()
        self._wifi_up.set()

    async def _clock_loop(self):
        while True:
            await self._wifi_up.wait()
            try:
                self._clock.sync()
                print("clock synced")
                self.refresh_now()
                delay = NTP_RESYNC_S
            except Exception as error:
                print("NTP failed:", error)
                delay = NTP_RETRY_S
            waited = 0
            while waited < delay:
                await asyncio.sleep(RSSI_INTERVAL_S)
                waited += RSSI_INTERVAL_S
                if self._wlan.isconnected():
                    try:
                        self._printer.link.rssi = self._wlan.status("rssi")
                    except (OSError, ValueError):
                        pass

