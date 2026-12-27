"""Printer states for every scene, with the same example data as the design mockups.

Import only after pico_fakes.install().
"""

from alabaster_screen.clock import Clock, days_from_civil
from alabaster_screen.state import Printer

TIMEZONE = "CET-1CEST,M3.5.0,M10.5.0/3"
NOW_MS = 1_000_000_000


def local_unix(hour, minute, second=0):
    """Unix time for 2026-10-22 at a local Oslo time (CEST, UTC+2)."""
    return days_from_civil(2026, 10, 22) * 86_400 + (hour - 2) * 3600 + minute * 60 + second


NOW = local_unix(12, 53, 30)


class FixedClock(Clock):
    def __init__(self, now=NOW, synced=True):
        super().__init__(TIMEZONE)
        self._fixed = now
        self.synced = synced

    def now(self):
        return self._fixed if self.synced else None


class Settings:
    printer_name = "Voron 2.4"
    moonraker_address = "voron.local:7125"
    release_temperature = 35
    presets = (("PLA", 200, 60), ("PETG", 240, 80), ("ABS", 250, 100))
    role = "glance"
    idle_image = "space"


def _status(state="standby", extruder=(24, 0), bed=(23, 0), **print_stats):
    stats = {"state": state, "filename": "", "print_duration": 0, "total_duration": 0, "filament_used": 0}
    stats.update(print_stats)
    return {
        "heaters": {"available_heaters": ["extruder", "heater_bed"], "available_sensors": ["temperature_sensor chamber"]},
        "temperature_sensor chamber": {"temperature": 41.2},
        "extruder": {"temperature": extruder[0], "target": extruder[1], "power": 0.82 if extruder[1] else 0},
        "heater_bed": {"temperature": bed[0], "target": bed[1], "power": 0.45 if bed[1] else 0},
        "fan": {"speed": 1.0 if state == "printing" else 0.0},
        "gcode_move": {"speed_factor": 1.0, "extrude_factor": 0.98},
        "toolhead": {"homed_axes": "xyz" if state in ("printing", "paused") else ""},
        "output_pin caselight": {"value": 1.0},
        "print_stats": stats,
        "virtual_sdcard": {"progress": 0.0, "file_position": 0},
        "display_status": {"progress": 0.0, "message": None},
        "webhooks": {"state": "ready", "state_message": "Printer is ready"},
    }


METADATA = {
    "estimated_time": 8100,
    "gcode_start_byte": 1000,
    "gcode_end_byte": 5_101_000,
    "filament_total": 10200,
    "filament_weight_total": 41,
    "layer_count": 180,
}
FILENAME = "Cable clip x8 PETG.gcode"


def base(now_ms=NOW_MS):
    printer = Printer("output_pin caselight")
    link = printer.link
    link.connected = link.ever_connected = True
    link.last_message_ms = now_ms
    link.klippy = "ready"
    link.hostname = "voron"
    link.klipper_version = "v0.13.0-112"
    link.moonraker_version = "v0.9.3-38"
    link.device_address = "192.168.1.57"
    link.rssi = -61
    link.components = ("spoolman",)
    printer.material.spool_id = 7
    printer.material.material = "PETG"
    printer.material.name = "Galaxy Black"
    printer.material.remaining_g = 612
    printer.history.apply([
        {"filename": FILENAME, "status": "completed", "end_time": local_unix(13, 42) - 86_400 * 0,
         "total_duration": 8280, "filament_used": 10200, "metadata": {"filament_weight_total": 41}},
        {"filename": "Benchy speed test.gcode", "status": "cancelled", "end_time": local_unix(9, 12), "total_duration": 2460},
        {"filename": "Spool holder v3.gcode", "status": "completed", "end_time": local_unix(7, 1), "total_duration": 18120},
        {"filename": "Fan duct CF.gcode", "status": "completed", "end_time": local_unix(1, 30), "total_duration": 13020},
        {"filename": "Bracket.gcode", "status": "completed", "end_time": local_unix(0, 30), "total_duration": 3000},
    ])
    printer.queue.apply([{"filename": "Gridfinity 2x2.gcode"}, {"filename": "Hook.gcode"}], "ready")
    printer.host.cpu_temperature = 52.4
    printer.host.cpu_usage = 12.0
    printer.apply_status(_status(), now_ms, NOW)
    return printer


def _start_job(printer, now_ms):
    printer.apply_status(_status("printing", (240, 240), (80, 80), filename=FILENAME), now_ms, NOW)
    printer.job.apply_metadata(FILENAME, METADATA)


def printing(now_ms=NOW_MS):
    printer = base(now_ms)
    _start_job(printer, now_ms)
    printer.apply_status(_status(
        "printing", (240.2, 240), (80.1, 80), filename=FILENAME, print_duration=3780, total_duration=3900,
        filament_used=4100, info={"current_layer": 87, "total_layer": 180},
    ), now_ms, NOW)
    printer.apply_status({"virtual_sdcard": {"progress": 0.47, "file_position": 1000 + 2_397_000}}, now_ms, NOW)
    return printer


def heating(now_ms=NOW_MS):
    printer = base(now_ms - 30_000)
    printer.apply_status(_status("printing", (130, 240), (62, 80), filename=FILENAME), now_ms - 30_000, NOW)
    printer.job.apply_metadata(FILENAME, METADATA)
    for step in range(16):
        t = now_ms - 30_000 + step * 2000
        printer.apply_status({
            "extruder": {"temperature": 130 + step * 3.8, "target": 240},
            "heater_bed": {"temperature": 62 + step * 0.6, "target": 80},
        }, t, NOW)
    return printer


def paused(now_ms=NOW_MS):
    printer = printing(now_ms - 7 * 60_000)
    printer.apply_status({"print_stats": {"state": "paused"}, "display_status": {"message": "Filament runout"}},
                         now_ms - 7 * 60_000, local_unix(13, 58))
    printer.link.last_message_ms = now_ms
    printer.job.print_duration = 7560
    return printer


def done(bed=62.0, now_ms=NOW_MS):
    printer = printing(now_ms)
    printer.apply_status(_status(
        "complete", (180, 0), (bed, 0), filename=FILENAME, print_duration=8160, total_duration=8280,
        filament_used=10200, info={"current_layer": 180, "total_layer": 180},
    ), now_ms, local_unix(14, 5))
    for step in range(12):
        printer.apply_status({"heater_bed": {"temperature": bed, "target": 0}}, now_ms + step * 2000, NOW)
    return printer


def ready(now_ms=NOW_MS):
    return base(now_ms)


def error(now_ms=NOW_MS):
    printer = printing(now_ms)
    printer.apply_status({"webhooks": {"state": "shutdown", "state_message": "MCU 'mcu' shutdown: Timer too close\nThis often indicates..."}}, now_ms, NOW)
    return printer


def offline(now_ms=NOW_MS):
    printer = printing(now_ms - 51 * 60_000)
    printer.link.connected = False
    printer.link.last_message_ms = now_ms - 51 * 60_000
    return printer


def connecting(now_ms=NOW_MS):
    printer = Printer()
    printer.link.device_address = "192.168.1.57"
    return printer


def starting(now_ms=NOW_MS):
    printer = base(now_ms)
    printer.link.klippy = "startup"
    printer.link.klippy_message = "Klipper is starting up"
    return printer


def settled(build):
    """A sample whose shown temperatures have caught up with the readings."""
    def make(*args, **kwargs):
        printer = build(*args, **kwargs)
        for heater in printer.thermals.heaters.values():
            heater.shown = int(round(heater.actual))
        return printer
    return make


printing, paused, ready, error, offline = (settled(build) for build in (printing, paused, ready, error, offline))
done = settled(done)

SCENES = {
    "printing": printing, "heating": heating, "paused": paused, "done": done,
    "done-cool": lambda now_ms=NOW_MS: done(34.0, now_ms), "ready": ready, "error": error,
    "offline": offline, "connecting": connecting, "starting": starting,
}
