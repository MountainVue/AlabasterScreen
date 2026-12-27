"""Glance: the auxiliary role. The printer's state picks the scene; nothing to operate."""

import time

from . import derive
from .canvas import BLACK, RIGHT, WHITE, WIDTH
from .clock import duration, minutes
from .derive import CONNECTING, DONE, ERROR, HEATING, OFFLINE, PAUSED, PRINTING, READY, STARTING
from .touch import SWIPE
from .widgets import (
    B12, B14, B18, B20, B24, B30, B36, B48, B60, S12,
    MARGIN as M,
    bar, big_temperature, chip, dotted_frame, join, label, page_dots, stat, wrap,
)

DETAILS = "details"
DETAILS_MS = 60_000
READING_INTERVAL_MS = 60_000
_DETAIL_SCENES = (READY, HEATING, PRINTING, PAUSED, DONE)
HEATER_NAMES = (("extruder", "Hotend", "hotend"), ("heater_bed", "Bed", "bed"))


class GlanceUi:
    def __init__(self, canvas, settings, clock):
        self.canvas = canvas
        self.settings = settings
        self.clock = clock
        self.finish = derive.FinishHold()
        self._details_until_ms = None
        self._error_at = None

    def render(self, printer, now_ms):
        """Draw the current scene; return (scene, alert)."""
        c = self.canvas
        scene = derive.scene(printer, now_ms)
        if scene == ERROR:
            if self._error_at is None:
                self._error_at = self.clock.now()
        else:
            self._error_at = None
        if self._showing_details(scene, now_ms):
            c.clear()
            self._draw_details(printer)
            return DETAILS, False
        c.clear(BLACK if scene == ERROR else WHITE)
        getattr(self, "_draw_" + scene)(printer, now_ms)
        return scene, scene in (ERROR, OFFLINE)

    def handle_gesture(self, gesture, printer, now_ms):
        """A sideways swipe opens or closes Details; returns True if the screen changes."""
        if gesture is None or gesture[0] != SWIPE:
            return False
        return self._toggle_details(printer, now_ms)

    def handle_key(self, key, printer, now_ms):
        return key in (0, 1) and self._toggle_details(printer, now_ms)

    def take_pressed(self):
        """Glance has no buttons to show as pressed."""
        return None

    def wake_at_ms(self):
        return self._details_until_ms

    def reading_interval_ms(self, interacting):
        return READING_INTERVAL_MS

    def _toggle_details(self, printer, now_ms):
        scene = derive.scene(printer, now_ms)
        if self._showing_details(scene, now_ms):
            self._details_until_ms = None
            return True
        if scene in _DETAIL_SCENES:
            self._details_until_ms = time.ticks_add(now_ms, DETAILS_MS)
            return True
        return False

    def _showing_details(self, scene, now_ms):
        until = self._details_until_ms
        if until is None:
            return False
        if scene not in _DETAIL_SCENES or time.ticks_diff(until, now_ms) <= 0:
            self._details_until_ms = None
            return False
        return True

    # Scenes, as in the approved mockups.

    def _draw_printing(self, printer, now_ms):
        c = self.canvas
        job = printer.job
        right = chip(c, WIDTH - M, 1, "PRINTING")
        c.text(B12, M, 12, derive.job_title(job.filename), max_width=right - M - 6)
        caption, hero, left = finish_figures(printer, self.clock, self.finish)
        label(c, M, 31, caption)
        # 60 px only for a time of day; a weekday or a duration is wider.
        c.text(B60 if len(hero) == 5 else B48, M - 2, 77, hero, tracking=-3)
        done = derive.progress(job)
        c.text(B30, WIDTH - M, 55, percent(done), align=RIGHT)
        c.text(S12, WIDTH - M, 73, left, align=RIGHT)
        bar(c, M, 86, WIDTH - 2 * M, 10, done)
        x = M
        for icon, text in footer_readings(printer, layers=True, fan=True):
            x += stat(c, x, 118, icon, text) + 22

    def _draw_heating(self, printer, now_ms):
        c = self.canvas
        job = printer.job
        right = chip(c, WIDTH - M, 1, "HEATING")
        title = derive.job_title(job.filename) if job.state == "printing" else "Preheating"
        c.text(B12, M, 12, title, max_width=right - M - 6)
        column = 0
        for name, title, icon in HEATER_NAMES:
            heater = printer.thermals.heater(name)
            if heater is None:
                continue
            x = M + column * 146
            c.icon(icon, 12, x, 22)
            label(c, x + 17, 33, title)
            width = big_temperature(c, B36, x - 1, 68, "%d" % shown(heater))
            if heater.target > 0:
                c.text(B14, x + width + 4, 68, "/%d°" % round(heater.target))
            bar(c, x, 76, 136, 8, heater.actual / heater.target if heater.target > 0 else 0)
            column += 1
        c.hline(M, 96, WIDTH - 2 * M)
        stat(c, M, 117, "clock", heating_eta(printer), name=B12)

    def _draw_paused(self, printer, now_ms):
        c = self.canvas
        job = printer.job
        c.fill_rect(0, 0, WIDTH, 20)
        c.icon("pause", 12, M, 4, WHITE)
        width = c.text(B14, M + 18, 15, "PAUSED", WHITE, tracking=1)
        if job.message:
            c.text(S12, WIDTH - M, 14, job.message, WHITE, align=RIGHT, max_width=WIDTH - 2 * M - width - 30)
        c.text(B12, M, 37, derive.job_title(job.filename), max_width=WIDTH - 2 * M)
        done = derive.progress(job)
        c.text(B36, M - 1, 73, percent(done), tracking=-1)
        c.text(B20, 112, 56, paused_since(job, self.clock, now_ms))
        c.text(S12, 112, 72, join([layers_text(job, "layer "), duration(job.print_duration) + " in"], S12, WIDTH - 112 - M, c))
        bar(c, M, 84, WIDTH - 2 * M, 8, done)
        x = M
        for icon, text in footer_readings(printer, spool=True):
            x += stat(c, x, 117, icon, text) + 24

    def _draw_done(self, printer, now_ms):
        c = self.canvas
        job = printer.job
        word, icon, font_name = done_word(job)
        c.round_fill(M, 8, 44, 44, 8)
        c.icon(icon, 28, M + 8, 16, WHITE)
        c.text(font_name, M + 54, 46, word, tracking=-1)
        c.text(B12, M, 71, derive.job_title(job.filename), max_width=WIDTH - 2 * M)
        c.text(S12, M, 87, done_line(printer, self.clock, c, WIDTH - 2 * M))
        c.hline(M, 97, WIDTH - 2 * M)
        bed = printer.thermals.heater("heater_bed")
        if bed is None:
            return
        release = self.settings.release_temperature
        if bed.actual <= release:
            c.round_fill(M, 101, WIDTH - 2 * M, 22, 5)
            c.icon("check", 12, M + 8, 106, WHITE)
            c.text(B14, M + 26, 117, "Bed %d° · ready to remove" % shown(bed), WHITE)
        else:
            c.icon("thermo", 14, M, 105)
            c.text(B14, M + 18, 117, "Bed %d°" % shown(bed))
            c.text(S12, WIDTH - M, 117, "remove part below %d°" % release, align=RIGHT)

    def _draw_ready(self, printer, now_ms):
        c = self.canvas
        right = chip(c, WIDTH - M, 1, "READY", filled=False)
        c.text(B12, M, 12, printer_name(printer, self.settings), max_width=right - M - 6)
        c.text(B36, M - 1, 52, "Ready")
        spool = spool_text(printer)
        if spool:
            stat(c, M, 72, "spool", spool, name=B12)
        c.round_rect(M, 82, WIDTH - 2 * M, 40, 5)
        last = printer.history.last()
        if last:
            c.icon("check" if last["status"] == "completed" else "cross", 12, M + 8, 90)
            c.text(B12, M + 26, 100, derive.job_title(last["filename"]), max_width=WIDTH - 2 * M - 26 - 56)
            c.text(S12, M + 26, 115, history_line(last, self.clock, c, WIDTH - 2 * M - 26 - 56))
        else:
            c.text(S12, M + 8, 106, "No prints yet")
        for row, (name, _, icon) in enumerate(HEATER_NAMES):
            heater = printer.thermals.heater(name)
            if heater is not None:
                c.icon(icon, 12, WIDTH - M - 46, 89 + row * 15)
                c.text(S12, WIDTH - M - 8, 100 + row * 15, "%d°" % shown(heater), align=RIGHT)

    def _draw_error(self, printer, now_ms):
        c = self.canvas
        link = printer.link
        shutdown = link.klippy == "shutdown"
        c.icon("warning", 24, M, 8, WHITE)
        c.text(B24, M + 32, 28, "Klipper shutdown" if shutdown else "Klipper error", WHITE)
        job = printer.job
        stopped = job.state in ("printing", "paused") or (job.state == "error" and job.filename)
        first = link.klippy_message.split("\n", 1)[0].strip() if link.klippy_message else ""
        lines = wrap(first, (WIDTH - 2 * M) // 8, 1 if stopped else 2)
        for index, line in enumerate(lines):
            c.text(B12, M, 56 + index * 18, line, WHITE)
        if stopped:
            c.text(S12, M, 74, join(["Print stopped at " + percent(derive.progress(job)), layers_text(job, "layer ")], S12, WIDTH - 2 * M, c), WHITE)
        c.hline(M, 90, WIDTH - 2 * M, WHITE)
        c.text(S12, M, 112, "Run FIRMWARE_RESTART" if shutdown else "Fix the config, then RESTART", WHITE)
        if self._error_at is not None:
            c.text(S12, WIDTH - M, 112, self.clock.time_of_day(self._error_at), WHITE, align=RIGHT)

    def _draw_offline(self, printer, now_ms):
        c = self.canvas
        right = chip(c, WIDTH - M, 1, "OFFLINE", filled=False, dashed=True)
        c.text(B12, M, 12, printer_name(printer, self.settings), max_width=right - M - 6)
        c.icon("wifi_off", 22, M, 26)
        c.text(B24, M + 30, 44, "No contact")
        silent_s = (derive.offline_for_ms(printer, now_ms) or 0) // 1000
        now = self.clock.now()
        heard = (
            "Last heard from " + self.clock.moment(now - silent_s, now) if now is not None
            else "Last heard " + minutes(silent_s) + " ago"
        )
        c.text(S12, M + 30, 60, heard + " · retrying")
        dotted_frame(c, M, 70, WIDTH - 2 * M, 56)
        label(c, M + 9, 87, "Last known")
        headline, detail = last_known(printer, self.clock, self.finish)
        c.text(B12, M + 9, 102, headline, max_width=WIDTH - 2 * M - 18)
        c.text(S12, M + 9, 116, detail, max_width=WIDTH - 2 * M - 18)

    def _draw_connecting(self, printer, now_ms):
        c = self.canvas
        right = chip(c, WIDTH - M, 1, "CONNECTING", filled=False, dashed=True)
        c.text(B12, M, 12, self.settings.printer_name or "AlabasterScreen", max_width=right - M - 6)
        c.text(B24, M, 50, "Connecting")
        c.text(S12, M, 70, "to " + self.settings.moonraker_address, max_width=WIDTH - 2 * M)
        address = printer.link.device_address
        c.text(S12, M, 86, ("Pico " + address) if address else "Joining Wi-Fi")

    def _draw_starting(self, printer, now_ms):
        c = self.canvas
        right = chip(c, WIDTH - M, 1, "STARTING", filled=False, dashed=True)
        c.text(B12, M, 12, printer_name(printer, self.settings), max_width=right - M - 6)
        c.text(B24, M, 50, "Klipper starting")
        message = printer.link.klippy_message.split("\n", 1)[0] if printer.link.klippy_message else ""
        for index, line in enumerate(wrap(message, (WIDTH - 2 * M) // 8, 2)):
            c.text(S12, M, 70 + index * 15, line)

    def _draw_details(self, printer):
        c = self.canvas
        label(c, M, 12, "Details")
        page_dots(c, 2, 1, WIDTH - M, 8)
        for index, (icon, name, value) in enumerate(detail_rows(printer)):
            column, row = index % 2, index // 2
            x = M + column * 146
            y = 22 + row * 34
            c.icon(icon, 12, x, y + 3)
            label(c, x + 17, y + 13, name)
            c.text(B18, x, y + 30, value, max_width=138)
            if column == 0:
                c.vline(M + 140, y + 2, 28)


# Text both roles share.


def shown(heater):
    return heater.shown if heater.shown is not None else int(round(heater.actual))


def percent(fraction):
    return "%d%%" % int(fraction * 100)


def printer_name(printer, settings):
    return settings.printer_name or printer.link.hostname or "Printer"


def layers_text(job, prefix=""):
    current = job.current_layer
    total = job.total_layer if job.total_layer is not None else job.layer_count
    if current is None:
        return ""
    return "%s%s/%s" % (prefix, current, "-" if total is None else total)


def finish_figures(printer, clock, hold):
    """(caption, hero, line beside it): the finish time once the clock is set."""
    job = printer.job
    left = derive.remaining(job)
    now = clock.now()
    if now is not None and left is not None:
        finish = hold.value(now + left, job.filename)
        return "Done at", clock.moment(finish, now), duration(left) + " left"
    if left is not None:
        return "Time left", duration(left), "elapsed " + duration(job.print_duration)
    return "Done at", "--:--", "estimating"


def footer_readings(printer, layers=False, fan=False, spool=False):
    readings = []
    if layers:
        text = layers_text(printer.job)
        if text:
            readings.append(("layers", text))
    for name, _, icon in HEATER_NAMES:
        heater = printer.thermals.heater(name)
        if heater is not None:
            readings.append((icon, "%d°" % shown(heater)))
    if fan and printer.outputs.fan_speed is not None:
        readings.append(("fan", percent(printer.outputs.fan_speed)))
    if spool and printer.material.material:
        readings.append(("spool", printer.material.material))
    return readings


def heating_eta(printer):
    seconds = derive.time_to_temperature(printer)
    if seconds is None:
        return "Heating"
    if seconds < 60:
        return "At temperature in under a minute"
    return "At temperature in ~%d min" % int((seconds + 59) // 60)


def paused_since(job, clock, now_ms):
    if job.paused_at is not None:
        return "since " + clock.moment(job.paused_at)
    if job.paused_at_ms is not None:
        return "for " + minutes(time.ticks_diff(now_ms, job.paused_at_ms) // 1000)
    return "paused"


def done_word(job):
    if job.state == "cancelled":
        return "Cancelled", "cross", B36
    if job.state == "error":
        return "Failed", "cross", B48
    return "Done", "check", B48


def done_line(printer, clock, c, max_width):
    job = printer.job
    last = printer.history.last()
    same = last is not None and last["filename"] == job.filename
    finished = job.finished_at if job.finished_at is not None else (last["end_time"] if same else None)
    seconds = job.total_duration or (last["duration"] if same else 0)
    grams = derive.filament_grams(job)
    material = printer.material.material
    return join(
        [
            ("Finished " + clock.moment(finished)) if finished else "",
            duration(seconds) if seconds else "",
            ("%d g %s" % (grams, material)).strip() if grams else "",
        ],
        S12, max_width, c,
    )


def history_line(job, clock, c, max_width):
    status = job["status"]
    word = "Done" if status == "completed" else "Cancelled" if status == "cancelled" else "Failed"
    grams = job["filament_weight"] if status == "completed" else None
    return join(
        [
            (word + " " + clock.moment(job["end_time"])) if job["end_time"] else word,
            duration(job["duration"]) if job["duration"] else "",
            ("%d g" % grams) if grams else "",
        ],
        S12, max_width, c,
    )


def spool_text(printer):
    material = printer.material
    name = (material.material + " " + material.name).strip()
    if not name:
        return ""
    if material.remaining_g is not None:
        return name + " · %d g" % material.remaining_g
    return name


def last_known(printer, clock, hold):
    job = printer.job
    title = derive.job_title(job.filename)
    if job.state in ("printing", "paused"):
        finish = hold.current(job.filename)
        detail = ("expected done " + clock.moment(finish)) if finish is not None else layers_text(job, "layer ")
        verb = "Printing " if job.state == "printing" else "Paused "
        return verb + title + " · " + percent(derive.progress(job)), detail
    if job.state in ("complete", "cancelled", "error"):
        return done_word(job)[0] + ": " + title, ""
    return "Ready", ""


def detail_rows(printer):
    rows = []
    for name, title, icon in HEATER_NAMES:
        heater = printer.thermals.heater(name)
        if heater is not None:
            value = "%d/%d°" % (shown(heater), round(heater.target)) if heater.target > 0 else "%d°" % shown(heater)
            rows.append((icon, title, value))
    chamber = printer.thermals.chamber()
    rows.append(("thermo", "Chamber", "%d°" % round(chamber) if chamber is not None else "-"))
    fan = printer.outputs.fan_speed
    rows.append(("fan", "Part fan", percent(fan) if fan is not None else "-"))
    motion = printer.motion
    rows.append(("gauge", "Speed · flow", "%d · %d%%" % (round(motion.speed_factor * 100), round(motion.extrude_factor * 100))))
    job = printer.job
    used = job.filament_used / 1000
    total = (job.filament_total or 0) / 1000
    rows.append(("spool", "Filament", ("%.1f / %.1f m" % (used, total)) if total else "%.1f m" % used))
    return rows[:6]
