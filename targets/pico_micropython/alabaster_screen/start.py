"""Puts the boot screen on the panel, then loads and runs the rest of the firmware behind it."""

try:
    import asyncio
except ImportError:
    import uasyncio as asyncio

import sys
import time

CRASH_RESTART_S = 10


def run():
    import device_config
    import machine

    from .boot import BootScreen
    from .canvas import Canvas
    from .epaper import EpaperDisplay
    from .settings import Settings

    settings = Settings(device_config)
    canvas = Canvas(settings.rotation)
    display = EpaperDisplay()
    # machine.reset(), which the crash handler below uses, restarts the RP2350
    # through its watchdog; power-on and the reset button do not.
    boot = BootScreen(canvas, restarted=machine.reset_cause() == getattr(machine, "WDT_RESET", None))
    boot.draw(boot.first_status())
    try:
        asyncio.run(display.show_cleared(canvas.to_panel()))
        boot.shown_ms = time.ticks_ms()
    except OSError as error:
        print("boot screen failed:", error)
        display.invalidate()

    import network

    from .app import AlabasterScreen
    from .clock import Clock
    from .keys import Keys
    from .state import Printer
    from .touch import TouchController

    clock = Clock(settings.timezone, settings.ntp_host)
    printer = Printer(settings.light)
    app = None

    def act(command, description):
        app.act(command, description)

    if settings.role == "console":
        from .console import ConsoleUi

        ui = ConsoleUi(canvas, settings, clock, act)
    else:
        from .glance import GlanceUi

        ui = GlanceUi(canvas, settings, clock)
    app = AlabasterScreen(
        settings, printer, clock, canvas, ui,
        display,
        TouchController(settings.rotation),
        Keys(),
        network.WLAN(network.STA_IF),
        machine.Pin("LED", machine.Pin.OUT),
        boot=boot,
    )
    if boot.shown_ms is not None:
        app.boot_shown()
    try:
        asyncio.run(app.run())
    except KeyboardInterrupt:
        pass
    except Exception as error:
        # An e-paper panel keeps its last image, so a stopped program would
        # leave stale data looking current. Restart instead.
        sys.print_exception(error)
        print("restarting in %d s" % CRASH_RESTART_S)
        time.sleep(CRASH_RESTART_S)
        machine.reset()
    finally:
        asyncio.new_event_loop()
