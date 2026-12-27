"""Values the screens show that Moonraker does not report directly."""

import time

from .state import ACTIVE_JOBS, FINISHED_JOBS

# The finish time only moves when the estimate shifts this much, so the
# largest figure on the panel does not twitch from minute to minute.
FINISH_HOLD_S = 120
HEATING_MARGIN = 2.0
# How long a dropped link may stay silent before the panel stops presenting
# its data as current.
OFFLINE_AFTER_MS = 30_000

CONNECTING = "connecting"
OFFLINE = "offline"
ERROR = "error"
STARTING = "starting"
READY = "ready"
HEATING = "heating"
PRINTING = "printing"
PAUSED = "paused"
DONE = "done"


def scene(printer, now_ms):
    """The state the panel presents, in order of precedence."""
    link = printer.link
    if not link.ever_connected:
        return CONNECTING
    if offline_for_ms(printer, now_ms) is not None:
        return OFFLINE
    if link.klippy in ("shutdown", "error"):
        return ERROR
    if link.klippy != "ready":
        return STARTING
    job = printer.job
    if job.state == "printing":
        return HEATING if job.filament_used <= 0 and is_heating(printer) else PRINTING
    if job.state == "paused":
        return PAUSED
    if job.state in FINISHED_JOBS:
        return DONE
    return HEATING if is_heating(printer) else READY


def offline_for_ms(printer, now_ms):
    """How long the link has been silent once that counts as offline, else None."""
    link = printer.link
    if link.connected or link.last_message_ms is None:
        return None
    silent = time.ticks_diff(now_ms, link.last_message_ms)
    return silent if silent >= OFFLINE_AFTER_MS else None


def _clamp01(value):
    return max(0.0, min(1.0, value))


def progress(job):
    """Fraction of the G-code body printed, as Mainsail and Fluidd compute it."""
    start, end = job.gcode_start_byte, job.gcode_end_byte
    if start is not None and end is not None and end > start:
        return _clamp01((job.file_position - start) / (end - start))
    return _clamp01(job.sd_progress if job.sd_progress > 0 else job.display_progress)


def remaining(job):
    """Seconds left: the slicer's estimate, weighted toward observed pace as the print advances."""
    if job.state not in ACTIVE_JOBS:
        return None
    done = progress(job)
    slicer = max(0.0, job.estimated_time - job.print_duration) if job.estimated_time else None
    pace = job.print_duration / done - job.print_duration if done > 0 and job.print_duration > 0 else None
    if slicer is not None and pace is not None:
        return (1 - done) * slicer + done * pace
    if slicer is not None:
        return slicer
    if pace is not None:
        return pace
    if job.filament_total and job.print_duration >= 60 and job.filament_used > 0:
        fraction = _clamp01(job.filament_used / job.filament_total)
        if fraction > 0:
            return job.print_duration / fraction - job.print_duration
    return None


def is_heating(printer):
    """True while the extruder or bed is still short of a target that is set."""
    for name in ("extruder", "heater_bed"):
        heater = printer.thermals.heater(name)
        if heater and heater.target > 0 and heater.actual < heater.target - HEATING_MARGIN:
            return True
    return False


def time_to_temperature(printer):
    """Seconds until every heating heater reaches its target, or None if unknown."""
    longest = None
    for heater in printer.thermals.heaters.values():
        if heater.target <= 0 or heater.actual >= heater.target - HEATING_MARGIN:
            continue
        rate = heater.rate()
        if rate is None or rate < 0.05:
            return None
        seconds = (heater.target - heater.actual) / rate
        longest = seconds if longest is None else max(longest, seconds)
    return longest


def filament_grams(job, used_mm=None):
    """Grams of filament used, from the slicer's total weight, or None."""
    used = job.filament_used if used_mm is None else used_mm
    if job.filament_weight and job.filament_total:
        return job.filament_weight * _clamp01(used / job.filament_total)
    return None


def job_title(filename):
    """A file name as people say it: no folders and no .gcode."""
    name = filename.rsplit("/", 1)[-1]
    for suffix in (".gcode", ".gco", ".g", ".bgcode"):
        if name.lower().endswith(suffix):
            return name[: -len(suffix)]
    return name


class FinishHold:
    def __init__(self):
        self._key = None
        self._value = None

    def value(self, finish, key):
        """Hold a finish time per job until it moves by FINISH_HOLD_S or more."""
        if finish is None:
            self._value = None
        elif key != self._key or self._value is None or abs(finish - self._value) >= FINISH_HOLD_S:
            self._value = finish
        self._key = key
        return self._value

    def current(self, key):
        """The finish time last shown for this job, or None."""
        return self._value if key == self._key else None
