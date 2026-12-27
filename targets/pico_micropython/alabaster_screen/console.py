"""Console: the primary role. Four pages on a rail, with the printer's controls."""

import time

from . import derive
from .canvas import BLACK, CENTER, RIGHT, WHITE, WIDTH
from .clock import duration, minutes
from .derive import CONNECTING, DONE, ERROR, HEATING, OFFLINE, PAUSED, PRINTING, READY, STARTING
from .glance import (
    HEATER_NAMES, done_word, finish_figures, footer_readings, history_line, layers_text, percent,
    printer_name, shown,
)
from .keys import CONFIRM, NEXT, PREVIOUS
from .touch import SCROLL, SWIPE, TAP
from .widgets import (
    B12, B14, B20, B24, B30, B36, S12, MARGIN as M, RAIL_WIDTH,
    bar, big_temperature, button, chip, label, rail, stat, tile, wrap,
)

NOW, HEAT, JOBS, MACHINE = range(4)
PAGE_COUNT = 4
X0 = 42  # content edge beside the rail
CONTENT = WIDTH - M - X0
ROWS = 4
NOTICE_MS = 10_000
INTERACTIVE_INTERVAL_MS = 10_000
IDLE_INTERVAL_MS = 60_000
# The confirm overlay's buttons, as (x, y, width, height, radius).
_CONFIRM_BACK = (M, 86, 136, 36, 5)
_CONFIRM_ACTION = (M + 144, 86, WIDTH - 2 * M - 144, 36, 5)


class Confirm:
    def __init__(self, title, lines, back, action, icon, run):
        self.title = title
        self.lines = lines
        self.back = back
        self.action = action
        self.icon = icon
        self.run = run


class ConsoleUi:
    def __init__(self, canvas, settings, clock, act):
        """act(command, description) runs command(session) and reports a failure back."""
        self.canvas = canvas
        self.settings = settings
        self.clock = clock
        self.act = act
        self.page = NOW
        self.scroll = 0
        self.confirm = None
        self.finish = derive.FinishHold()
        self._notice = None
        self._pressed = None
        self._notice_until_ms = None
        self._regions = []

    def render(self, printer, now_ms):
        """Draw the current page; return (screen key, alert)."""
        c = self.canvas
        c.clear()
        self._regions = []
        scene = derive.scene(printer, now_ms)
        if self.confirm is not None:
            self._draw_confirm()
            return "confirm", False
        rail(c, self.page)
        for index in range(PAGE_COUNT):
            # The page that opens is feedback enough for a tab.
            self._region(0, index * 32, RAIL_WIDTH, 32, lambda index=index: self._go(index), pressable=False)
        draw = (self._draw_now, self._draw_heat, self._draw_jobs, self._draw_machine)[self.page]
        draw(printer, scene, now_ms)
        if self._notice is not None:
            if time.ticks_diff(self._notice_until_ms, now_ms) > 0:
                c.fill_rect(RAIL_WIDTH, 106, WIDTH - RAIL_WIDTH, 22)
                c.icon("warning", 12, X0, 111, WHITE)
                c.text(S12, X0 + 18, 121, self._notice, WHITE, max_width=CONTENT - 18)
            else:
                self._notice = None
        # Never an alert: the Console shows an error or a lost connection on
        # its usual white page, which changes in place like any other. A full
        # refresh here flashes the panel for a change of a few words.
        return "page%d-%s" % (self.page, scene), False

    def notify(self, text, now_ms):
        """Show a failure until it times out; nothing is retried on its own."""
        self._notice = text
        self._notice_until_ms = time.ticks_add(now_ms, NOTICE_MS)

    def wake_at_ms(self):
        return self._notice_until_ms if self._notice is not None else None

    def reading_interval_ms(self, interacting):
        return INTERACTIVE_INTERVAL_MS if interacting else IDLE_INTERVAL_MS

    def handle_gesture(self, gesture, printer, now_ms):
        if gesture is None:
            return False
        kind, detail = gesture
        if kind == TAP:
            x, y = detail
            for left, top, width, height, action, shape in reversed(self._regions):
                if left <= x < left + width and top <= y < top + height:
                    self._pressed = shape
                    action()
                    return True
            return False
        if self.confirm is not None:
            return False
        if kind == SWIPE:
            return self._go((self.page + detail) % PAGE_COUNT)
        if kind == SCROLL and self.page == JOBS:
            limit = max(0, len(printer.history.jobs) - ROWS)
            scroll = max(0, min(limit, self.scroll + detail * ROWS))
            changed = scroll != self.scroll
            self.scroll = scroll
            return changed
        return False

    def handle_key(self, key, printer, now_ms):
        if self.confirm is not None:
            if key == CONFIRM:
                self._pressed = _CONFIRM_ACTION
                self._accept()
            elif key == PREVIOUS:
                self._pressed = _CONFIRM_BACK
                self.confirm = None
            else:
                return False
            return True
        if key == PREVIOUS:
            return self._go((self.page - 1) % PAGE_COUNT)
        if key == NEXT:
            return self._go((self.page + 1) % PAGE_COUNT)
        return False

    def _go(self, page):
        changed = page != self.page
        self.page = page
        if page != JOBS:
            self.scroll = 0
        return changed

    def take_pressed(self):
        """The (x, y, width, height, radius) of the control just pressed, once; else None."""
        pressed, self._pressed = self._pressed, None
        return pressed

    def _region(self, x, y, width, height, action, shape=None, pressable=True):
        """A tap target; shape is the drawn control that inverts when it is pressed."""
        if pressable and shape is None:
            shape = (x, y, width, height, 5)
        self._regions.append((x, y, width, height, action, shape if pressable else None))

    def _ask(self, confirm):
        self.confirm = confirm

    def _accept(self):
        confirm = self.confirm
        self.confirm = None
        confirm.run()

    def _command(self, description, command):
        return lambda: self.act(command, description)

    # Now

    def _draw_now(self, printer, scene, now_ms):
        if scene in (PRINTING, PAUSED) or (scene == HEATING and printer.job.state == "printing"):
            self._draw_now_job(printer, scene)
        elif scene in (READY, DONE, HEATING):
            self._draw_now_idle(printer, scene)
        elif scene == ERROR:
            self._draw_now_error(printer)
        else:
            self._draw_now_waiting(printer, scene, now_ms)

    def _draw_now_job(self, printer, scene):
        c = self.canvas
        job = printer.job
        right = chip(c, WIDTH - M, 1, {PRINTING: "PRINTING", PAUSED: "PAUSED", HEATING: "HEATING"}[scene])
        c.text(B12, X0, 12, derive.job_title(job.filename), max_width=right - X0 - 6)
        done = derive.progress(job)
        if scene == HEATING:
            extruder = printer.thermals.heater("extruder")
            if extruder is not None:
                width = big_temperature(c, B36, X0 - 1, 49, "%d" % shown(extruder))
                c.text(B14, X0 + width + 4, 49, "/%d°" % round(extruder.target))
            c.text(S12, WIDTH - M, 49, _heating_eta(printer), align=RIGHT)
        else:
            c.text(B36, X0 - 1, 49, percent(done), tracking=-1)
            _, hero, left = finish_figures(printer, self.clock, self.finish)
            c.text(B20, WIDTH - M, 34, hero, align=RIGHT)
            c.text(S12, WIDTH - M, 49, left, align=RIGHT)
        bar(c, X0, 56, CONTENT, 8, done)
        x = X0
        readings = footer_readings(printer)
        layers = layers_text(job)
        if layers:
            readings.append(("layers", layers))
        for icon, text in readings:
            x += stat(c, x, 85, icon, text) + 16
        if scene == PAUSED:
            button(c, X0, 94, 120, 30, "play", "Resume")
            self._region(X0, 94, 120, 30, self._command("Resume", lambda session: session.resume()))
        else:
            button(c, X0, 94, 120, 30, "pause", "Pause")
            self._region(X0, 94, 120, 30, self._command("Pause", lambda session: session.pause()))
        button(c, X0 + 128, 94, CONTENT - 128, 30, "stop", "Cancel")
        self._region(X0 + 128, 94, CONTENT - 128, 30, lambda: self._ask(Confirm(
            "Cancel this print?",
            (
                derive.job_title(job.filename),
                " · ".join((
                    percent(done) + " done",
                    _duration_text(job.print_duration) + " in",
                ) + ((("%d g used" % derive.filament_grams(job)),) if derive.filament_grams(job) else ())),
                "Heaters turn off, part stays put.",
            ),
            "Keep printing", "Cancel", "stop",
            self._command("Cancel", lambda session: session.cancel()),
        )))

    def _draw_now_idle(self, printer, scene):
        c = self.canvas
        job = printer.job
        if scene == DONE:
            word = done_word(job)[0]
            right = chip(c, WIDTH - M, 1, word.upper(), filled=False)
        elif scene == HEATING:
            word = "Heating"
            right = chip(c, WIDTH - M, 1, "HEATING")
        else:
            word = "Ready"
            right = chip(c, WIDTH - M, 1, "READY", filled=False)
        c.text(B12, X0, 12, printer_name(printer, self.settings), max_width=right - X0 - 6)
        c.text(B30, X0 - 1, 46, word)
        x = X0
        readings = footer_readings(printer)
        material = printer.material
        if material.material:
            text = material.material + (" · %d g" % material.remaining_g if material.remaining_g is not None else "")
            readings.append(("spool", text))
        for icon, text in readings:
            x += stat(c, x, 70, icon, text, name=B12) + 14

        last = printer.history.last()
        enabled = last is not None and printer.link.klippy == "ready"
        self._big_button(X0, "play", "Reprint", derive.job_title(last["filename"]) if last else "No prints yet", enabled)
        if enabled:
            self._region(X0, 82, 120, 42, lambda: self._ask(_reprint_confirm(self, last)))

        if scene == HEATING:
            self._big_button(X0 + 128, "flame", "Heaters off", "cool down", True)
            self._region(X0 + 128, 82, CONTENT - 128, 42, self._command("Heaters off", lambda session: session.gcode("TURN_OFF_HEATERS")))
        else:
            name, extruder, bed = _preset_for(printer, self.settings.presets)
            self._big_button(X0 + 128, "flame", "Preheat", "%s %d/%d" % (name, extruder, bed), True)
            self._region(X0 + 128, 82, CONTENT - 128, 42, self._command("Preheat", _preheat(extruder, bed)))

    def _big_button(self, x, icon, title, subtitle, enabled):
        c = self.canvas
        width = 120 if x == X0 else CONTENT - 128
        if enabled:
            c.round_rect(x, 82, width, 42, 5, thickness=2)
        else:
            button(c, x, 82, width, 42, None, "", enabled=False)
        c.icon(icon, 14, x + 10, 91)
        c.text(B14, x + 30, 103, title, max_width=width - 36)
        c.text(S12, x + 10, 118, subtitle, max_width=width - 16)

    def _draw_now_error(self, printer):
        c = self.canvas
        link = printer.link
        right = chip(c, WIDTH - M, 1, "SHUTDOWN" if link.klippy == "shutdown" else "ERROR")
        c.text(B12, X0, 12, printer_name(printer, self.settings), max_width=right - X0 - 6)
        c.icon("warning", 16, X0, 22)
        c.text(B20, X0 + 22, 37, "Klipper shutdown" if link.klippy == "shutdown" else "Klipper error")
        first = link.klippy_message.split("\n", 1)[0].strip() if link.klippy_message else ""
        for index, line in enumerate(wrap(first, CONTENT // 8, 2)):
            c.text(S12, X0, 58 + index * 14, line)
        button(c, X0, 90, CONTENT, 34, "restart", "Firmware restart")
        self._region(X0, 90, CONTENT, 34, lambda: self._ask(_restart_confirm(self)))

    def _draw_now_waiting(self, printer, scene, now_ms):
        c = self.canvas
        title, chip_text, line = {
            OFFLINE: ("No contact", "OFFLINE", "Last heard %s ago · retrying" % _ago(printer, now_ms)),
            CONNECTING: ("Connecting", "CONNECTING", "to " + self.settings.moonraker_address),
            STARTING: ("Klipper starting", "STARTING", printer.link.klippy_message.split("\n", 1)[0]),
        }[scene]
        right = chip(c, WIDTH - M, 1, chip_text, filled=False, dashed=True)
        c.text(B12, X0, 12, printer_name(printer, self.settings), max_width=right - X0 - 6)
        if scene == OFFLINE:
            c.icon("wifi_off", 22, X0, 30)
            c.text(B24, X0 + 30, 48, title)
        else:
            c.text(B24, X0, 48, title)
        for index, text in enumerate(wrap(line, CONTENT // 8, 2)):
            c.text(S12, X0, 72 + index * 15, text)

    # Heat

    def _draw_heat(self, printer, scene, now_ms):
        c = self.canvas
        for row, (name, title, icon) in enumerate(HEATER_NAMES):
            heater = printer.thermals.heater(name)
            if heater is None:
                continue
            y = 2 + row * 42
            c.icon(icon, 12, X0, y + 1)
            label(c, X0 + 17, y + 12, title)
            width = big_temperature(c, B30, X0 - 1, y + 38, "%d" % shown(heater))
            c.text(B14, X0 + width + 4, y + 38, "/%d°" % round(heater.target) if heater.target > 0 else " off")
            if heater.power is not None:
                label(c, WIDTH - M, y + 12, "power", align=RIGHT)
                bar(c, WIDTH - M - 92, y + 28, 92, 8, heater.power)
        presets = tuple(self.settings.presets) + (("Off", 0, 0),)
        width = (CONTENT - (len(presets) - 1) * 4) // len(presets)
        ready = printer.link.klippy == "ready" and printer.link.connected
        extruder = printer.thermals.heater("extruder")
        bed = printer.thermals.heater("heater_bed")
        targets = (round(extruder.target) if extruder else 0, round(bed.target) if bed else 0)
        for index, (name, hot, cold) in enumerate(presets):
            x = X0 + index * (width + 4)
            active = targets == (hot, cold)
            if active:
                c.round_fill(x, 88, width, 36, 5)
            elif ready:
                c.round_rect(x, 88, width, 36, 5, thickness=2)
            else:
                button(c, x, 88, width, 36, None, "", enabled=False)
            color = WHITE if active else BLACK
            c.text(B14, x + width // 2, 104, name, color, align=CENTER, max_width=width - 6)
            c.text(S12, x + width // 2, 118, "%d/%d" % (hot, cold) if hot or cold else "cool", color, align=CENTER, max_width=width - 2)
            if ready and not active:
                command = _preheat(hot, cold) if hot or cold else (lambda session: session.gcode("TURN_OFF_HEATERS"))
                self._region(x, 88, width, 36, self._command("Set " + name, command))

    # Jobs

    def _draw_jobs(self, printer, scene, now_ms):
        c = self.canvas
        label(c, X0, 12, "Recent")
        queued = len(printer.queue.files)
        printing = printer.job.state in ("printing", "paused")
        if queued:
            text = "Queue %d" % queued
            width = c.text_width(B12, text)
            c.icon("menu", 12, WIDTH - M - width - 16, 2)
            c.text(B12, WIDTH - M, 12, text, align=RIGHT)
            if not printing and printer.link.klippy == "ready":
                self._region(WIDTH - M - width - 20, 0, width + 20, 18, lambda: self._ask(Confirm(
                    "Start the queue?",
                    (printer.queue.files[0], "%d file%s queued" % (queued, "" if queued == 1 else "s"), ""),
                    "Back", "Start", "play",
                    self._command("Start queue", lambda session: session.start_queue()),
                )), (WIDTH - M - width - 20, 0, width + 23, 17, 3))
        jobs = printer.history.jobs
        if not jobs:
            c.text(S12, X0, 50, "No prints yet")
            return
        visible = jobs[self.scroll:self.scroll + ROWS]
        for index, job in enumerate(visible):
            y = 18 + index * 27
            c.icon("check" if job["status"] == "completed" else "cross", 12, X0, y + 8)
            c.text(B14, X0 + 18, y + 18, derive.job_title(job["filename"]), max_width=CONTENT - 18 - 60)
            c.text(S12, WIDTH - M - 8, y + 18, _duration_text(job["duration"]), align=RIGHT)
            if index < len(visible) - 1:
                c.dots(X0, y + 26, CONTENT - 6, 1)
            if not printing and printer.link.klippy == "ready":
                self._region(
                    X0, y, CONTENT, 27, lambda job=job: self._ask(_reprint_confirm(self, job)),
                    (X0 - 3, y + 1, CONTENT + 3, 24, 3),
                )
        if len(jobs) > ROWS:
            track = 106
            thumb = max(8, track * ROWS // len(jobs))
            top = 18 + (track - thumb) * self.scroll // max(1, len(jobs) - ROWS)
            c.dots(WIDTH - 3, 18, 2, track)
            c.fill_rect(WIDTH - 3, top, 2, thumb)

    # Machine

    def _draw_machine(self, printer, scene, now_ms):
        c = self.canvas
        ready = printer.link.connected and printer.link.klippy == "ready"
        busy = printer.job.state in ("printing", "paused")
        outputs = printer.outputs
        motion = printer.motion
        width = (CONTENT - 2 * 4) // 3
        light_known = bool(outputs.light_object)
        fan = outputs.fan_speed
        host = printer.host
        tiles = (
            (
                "bulb_on" if outputs.light else "bulb", "Light",
                ("On" if outputs.light else "Off") if light_known else "Not set",
                bool(outputs.light), ready and light_known, False,
                self._command("Light", _light_toggle(outputs.light_object, not outputs.light)) if light_known else None,
            ),
            (
                "fan", "Part fan", percent(fan) if fan is not None else "-", False, ready and not busy, False,
                self._command("Part fan", lambda session, on=not (fan or 0): session.gcode("M106 S255" if on else "M107")),
            ),
            (
                "motor", "Motors", "Locked" if motion.homed_axes else "Off", False, ready and not busy, False,
                self._command("Motors off", lambda session: session.gcode("M84")),
            ),
            (
                "home", "Home", motion.homed_axes.upper() or "XYZ", False, ready and not busy, False,
                self._command("Home", lambda session: session.gcode("G28")),
            ),
            (
                "restart", "Firmware", "Restart", False, printer.link.connected, False,
                lambda: self._ask(_restart_confirm(self)),
            ),
            (
                "thermo", "Host",
                " ".join(part for part in (
                    "%d°" % round(host.cpu_temperature) if host.cpu_temperature is not None else "",
                    "%d%%" % round(host.cpu_usage) if host.cpu_usage is not None else "",
                ) if part) or "-",
                False, True, True, None,
            ),
        )
        for index, (icon, title, value, on, enabled, info, action) in enumerate(tiles):
            x = X0 + (index % 3) * (width + 4)
            y = 2 + (index // 3) * 54
            tile(c, x, y, width, 50, icon, title, value, on=on, enabled=enabled, info=info)
            if enabled and action is not None:
                self._region(x, y, width, 50, action, (x, y, width, 50, 6))
        link = printer.link
        parts = ["Pico " + (link.device_address or "-")]
        if link.rssi is not None:
            parts.append("%d dBm" % link.rssi)
        c.text(S12, X0, 123, " · ".join(parts), max_width=CONTENT)

    # Confirm

    def _draw_confirm(self):
        c = self.canvas
        confirm = self.confirm
        c.fill_rect(0, 0, WIDTH, 22)
        c.icon("warning", 14, M, 4, WHITE)
        c.text(B14, M + 20, 16, confirm.title, WHITE, max_width=WIDTH - 2 * M - 20)
        first, second, third = (tuple(confirm.lines) + ("", "", ""))[:3]
        c.text(B14, M, 44, first, max_width=WIDTH - 2 * M)
        c.text(S12, M, 60, second, max_width=WIDTH - 2 * M)
        c.text(S12, M, 74, third, max_width=WIDTH - 2 * M)
        button(c, *_CONFIRM_BACK[:4], None, confirm.back)
        button(c, *_CONFIRM_ACTION[:4], confirm.icon, confirm.action, filled=True)
        self._region(M, 86, 136, 36, self._dismiss, _CONFIRM_BACK)
        self._region(M + 144, 86, WIDTH - 2 * M - 144, 36, self._accept, _CONFIRM_ACTION)

    def _dismiss(self):
        self.confirm = None


def _duration_text(seconds):
    return duration(seconds) if seconds else "-"


def _heating_eta(printer):
    seconds = derive.time_to_temperature(printer)
    if seconds is None:
        return "heating"
    return "hot in ~%d min" % max(1, int((seconds + 59) // 60))


def _ago(printer, now_ms):
    return minutes((derive.offline_for_ms(printer, now_ms) or 0) // 1000)


def _preset_for(printer, presets):
    """The preset named for the loaded spool's material, else the first."""
    material = printer.material.material.upper()
    for preset in presets:
        if preset[0].upper() == material:
            return preset
    return presets[0]


def _preheat(extruder, bed):
    script = "SET_HEATER_TEMPERATURE HEATER=extruder TARGET=%d\nSET_HEATER_TEMPERATURE HEATER=heater_bed TARGET=%d" % (extruder, bed)
    return lambda session: session.gcode(script)


def _light_toggle(light_object, on):
    kind, name = light_object.split(" ", 1)
    if kind == "output_pin":
        script = "SET_PIN PIN=%s VALUE=%d" % (name, 1 if on else 0)
    else:
        level = 1 if on else 0
        script = "SET_LED LED=%s RED=%d GREEN=%d BLUE=%d" % (name, level, level, level)
    return lambda session: session.gcode(script)


def _reprint_confirm(ui, job):
    filename = job["filename"]
    return Confirm(
        "Print this again?",
        (derive.job_title(filename), history_line(job, ui.clock, ui.canvas, WIDTH - 2 * M), "Check the bed is clear."),
        "Back", "Print", "play",
        ui._command("Print", lambda session: session.start_print(filename)),
    )


def _restart_confirm(ui):
    return Confirm(
        "Restart the firmware?",
        ("FIRMWARE_RESTART", "Klipper and its MCUs restart.", "Any running print stops."),
        "Back", "Restart", "restart",
        ui._command("Firmware restart", lambda session: session.firmware_restart()),
    )
