"""Printer state as Moonraker reports it, split into small domain stores."""

JOB_STATES = ("standby", "printing", "paused", "complete", "cancelled", "error")
ACTIVE_JOBS = ("printing", "paused")
FINISHED_JOBS = ("complete", "cancelled", "error")

# A shown temperature follows a small change only once the reading has stayed
# a whole degree away for this long, so 239/240 jitter never reaches the
# panel. A move of TEMPERATURE_JUMP or more, as while heating, shows at once.
TEMPERATURE_HOLD_MS = 10_000
TEMPERATURE_JUMP = 3
RATE_WINDOW_MS = 30_000


def _number(value):
    return isinstance(value, (int, float)) and not isinstance(value, bool)


def _float(source, key, default):
    value = source.get(key)
    return float(value) if _number(value) else default


def _string(source, key, default):
    value = source.get(key)
    return value if isinstance(value, str) else default


def _int_or_none(value):
    return value if isinstance(value, int) and not isinstance(value, bool) else None


class Link:
    def __init__(self):
        self.connected = False
        self.ever_connected = False
        self.last_message_ms = None
        self.klippy = "unknown"
        self.klippy_message = ""
        self.device_address = ""
        self.rssi = None
        self.hostname = ""
        self.klipper_version = ""
        self.moonraker_version = ""
        self.components = ()


class Job:
    def __init__(self):
        self.state = "unknown"
        self.filename = ""
        self.print_duration = 0.0
        self.total_duration = 0.0
        self.filament_used = 0.0
        self.current_layer = None
        self.total_layer = None
        self.file_position = 0
        self.sd_progress = 0.0
        self.display_progress = 0.0
        self.message = ""
        self.paused_at = None
        self.paused_at_ms = None
        self.finished_at = None
        self.metadata_filename = ""
        self.estimated_time = None
        self.gcode_start_byte = None
        self.gcode_end_byte = None
        self.filament_total = None
        self.filament_weight = None
        self.layer_count = None

    def apply_metadata(self, filename, metadata):
        if filename != self.filename or not isinstance(metadata, dict):
            return False
        self.metadata_filename = filename
        self.estimated_time = _positive(metadata.get("estimated_time"))
        self.gcode_start_byte = _number_or_none(metadata.get("gcode_start_byte"))
        self.gcode_end_byte = _number_or_none(metadata.get("gcode_end_byte"))
        self.filament_total = _positive(metadata.get("filament_total"))
        self.filament_weight = _positive(metadata.get("filament_weight_total"))
        self.layer_count = _int_or_none(metadata.get("layer_count"))
        return True

    def needs_metadata(self):
        return bool(self.filename) and self.filename != self.metadata_filename

    def _clear_metadata(self):
        self.metadata_filename = ""
        self.estimated_time = None
        self.gcode_start_byte = None
        self.gcode_end_byte = None
        self.filament_total = None
        self.filament_weight = None
        self.layer_count = None


class Heater:
    def __init__(self, name):
        self.name = name
        self.actual = 0.0
        self.target = 0.0
        self.power = None
        self.shown = None
        self._away_since_ms = None
        self._samples = []

    def update(self, values, now_ms):
        self.actual = _float(values, "temperature", self.actual)
        self.target = _float(values, "target", self.target)
        if _number(values.get("power")):
            self.power = max(0.0, min(1.0, float(values["power"])))
        if "temperature" in values:
            self._hold(now_ms)
            self._sample(now_ms)

    def rate(self):
        """Degrees per second over the last 30 s, or None without enough history."""
        if len(self._samples) < 2:
            return None
        (first_ms, first), (last_ms, last) = self._samples[0], self._samples[-1]
        if last_ms - first_ms < 10_000:
            return None
        return (last - first) * 1000 / (last_ms - first_ms)

    def _hold(self, now_ms):
        if self.shown is None or abs(self.actual - self.shown) >= TEMPERATURE_JUMP:
            self.shown = int(round(self.actual))
            self._away_since_ms = None
        elif abs(self.actual - self.shown) >= 1:
            if self._away_since_ms is None:
                self._away_since_ms = now_ms
            elif now_ms - self._away_since_ms >= TEMPERATURE_HOLD_MS:
                self.shown = int(round(self.actual))
                self._away_since_ms = None
        else:
            self._away_since_ms = None

    def _sample(self, now_ms):
        if self._samples and now_ms - self._samples[-1][0] < 2000:
            return
        self._samples.append((now_ms, self.actual))
        while now_ms - self._samples[0][0] > RATE_WINDOW_MS:
            self._samples.pop(0)


class Thermals:
    def __init__(self):
        self.heaters = {}
        self.sensors = {}
        self.heater_names = ()
        self.sensor_names = ()

    def heater(self, name):
        return self.heaters.get(name)

    def set_available(self, heaters, sensors):
        self.heater_names = tuple(name for name in heaters if isinstance(name, str))
        self.sensor_names = tuple(
            name for name in sensors if isinstance(name, str) and name not in self.heater_names
        )
        for name in self.heater_names:
            if name not in self.heaters:
                self.heaters[name] = Heater(name)

    def chamber(self):
        """A chamber reading, if any sensor or heater is named for one."""
        for name in self.sensor_names + self.heater_names:
            if "chamber" in name:
                heater = self.heaters.get(name)
                return heater.actual if heater else self.sensors.get(name)
        return None


class Motion:
    def __init__(self):
        self.speed_factor = 1.0
        self.extrude_factor = 1.0
        self.live_velocity = 0.0
        self.homed_axes = ""


class Outputs:
    def __init__(self, light_object=""):
        self.fan_speed = None
        self.light_object = light_object
        self.light = None


class Material:
    def __init__(self):
        self.spool_id = None
        self.name = ""
        self.material = ""
        self.remaining_g = None

    def apply_spool(self, spool):
        if not isinstance(spool, dict):
            self.name, self.material, self.remaining_g = "", "", None
            return
        filament = spool.get("filament") if isinstance(spool.get("filament"), dict) else {}
        self.material = _string(filament, "material", "")
        self.name = _string(filament, "name", "")
        self.remaining_g = _number_or_none(spool.get("remaining_weight"))


class History:
    def __init__(self):
        self.jobs = []

    def apply(self, jobs):
        self.jobs = [
            {
                "filename": _string(job, "filename", ""),
                "status": _string(job, "status", ""),
                "end_time": _number_or_none(job.get("end_time")),
                "duration": _float(job, "total_duration", 0.0),
                "filament_used": _float(job, "filament_used", 0.0),
                "filament_weight": _positive((job.get("metadata") or {}).get("filament_weight_total"))
                if isinstance(job.get("metadata"), dict) else None,
            }
            for job in jobs
            if isinstance(job, dict) and job.get("status") != "in_progress"
        ]

    def last(self):
        return self.jobs[0] if self.jobs else None


class Queue:
    def __init__(self):
        self.files = []
        self.state = ""

    def apply(self, jobs, state):
        if isinstance(jobs, list):
            self.files = [_string(job, "filename", "") for job in jobs if isinstance(job, dict)]
        if isinstance(state, str):
            self.state = state


class Host:
    def __init__(self):
        self.cpu_temperature = None
        self.cpu_usage = None

    def apply_proc_stats(self, stats):
        if _number(stats.get("cpu_temp")):
            self.cpu_temperature = float(stats["cpu_temp"])
        usage = stats.get("system_cpu_usage")
        if isinstance(usage, dict) and _number(usage.get("cpu")):
            self.cpu_usage = float(usage["cpu"])


class Printer:
    def __init__(self, light_object=""):
        self.link = Link()
        self.job = Job()
        self.thermals = Thermals()
        self.motion = Motion()
        self.outputs = Outputs(light_object)
        self.material = Material()
        self.history = History()
        self.queue = Queue()
        self.host = Host()

    def apply_server_info(self, info):
        if not isinstance(info, dict):
            return
        link = self.link
        link.moonraker_version = _string(info, "moonraker_version", link.moonraker_version)
        link.klippy = _string(info, "klippy_state", link.klippy)
        if isinstance(info.get("components"), list):
            link.components = tuple(info["components"])

    def apply_printer_info(self, info):
        if not isinstance(info, dict):
            return
        link = self.link
        link.hostname = _string(info, "hostname", link.hostname)
        link.klipper_version = _string(info, "software_version", link.klipper_version)
        link.klippy_message = _string(info, "state_message", link.klippy_message)

    def apply_status(self, status, now_ms, now_unix=None):
        """Merge a partial printer.objects status."""
        job = self.job
        previous_state = job.state

        stats = status.get("print_stats")
        if isinstance(stats, dict):
            state = stats.get("state")
            if isinstance(state, str):
                job.state = state if state in JOB_STATES else "unknown"
            job.filename = _string(stats, "filename", job.filename)
            job.print_duration = _float(stats, "print_duration", job.print_duration)
            job.total_duration = _float(stats, "total_duration", job.total_duration)
            job.filament_used = _float(stats, "filament_used", job.filament_used)
            info = stats.get("info")
            if isinstance(info, dict):
                if "current_layer" in info:
                    job.current_layer = _int_or_none(info["current_layer"])
                if "total_layer" in info:
                    job.total_layer = _int_or_none(info["total_layer"])

        sdcard = status.get("virtual_sdcard")
        if isinstance(sdcard, dict):
            job.sd_progress = _float(sdcard, "progress", job.sd_progress)
            if _number(sdcard.get("file_position")):
                job.file_position = int(sdcard["file_position"])

        display = status.get("display_status")
        if isinstance(display, dict):
            job.display_progress = _float(display, "progress", job.display_progress)
            if "message" in display:
                job.message = display["message"] if isinstance(display["message"], str) else ""

        if job.filename != job.metadata_filename:
            job._clear_metadata()

        if job.state != previous_state:
            if job.state == "paused":
                job.paused_at, job.paused_at_ms = now_unix, now_ms
            elif job.state in FINISHED_JOBS and previous_state in ACTIVE_JOBS:
                job.finished_at = now_unix
            elif job.state == "printing":
                job.finished_at = None

        thermals = self.thermals
        heaters = status.get("heaters")
        if isinstance(heaters, dict):
            thermals.set_available(
                heaters.get("available_heaters") or thermals.heater_names,
                heaters.get("available_sensors") or thermals.sensor_names,
            )
        for name in thermals.heater_names:
            values = status.get(name)
            if isinstance(values, dict):
                thermals.heaters[name].update(values, now_ms)
        for name in thermals.sensor_names:
            values = status.get(name)
            if isinstance(values, dict) and _number(values.get("temperature")):
                thermals.sensors[name] = float(values["temperature"])

        motion = self.motion
        move = status.get("gcode_move")
        if isinstance(move, dict):
            motion.speed_factor = _float(move, "speed_factor", motion.speed_factor)
            motion.extrude_factor = _float(move, "extrude_factor", motion.extrude_factor)
        report = status.get("motion_report")
        if isinstance(report, dict):
            motion.live_velocity = _float(report, "live_velocity", motion.live_velocity)
        toolhead = status.get("toolhead")
        if isinstance(toolhead, dict):
            motion.homed_axes = _string(toolhead, "homed_axes", motion.homed_axes)

        outputs = self.outputs
        fan = status.get("fan")
        if isinstance(fan, dict) and _number(fan.get("speed")):
            outputs.fan_speed = max(0.0, min(1.0, float(fan["speed"])))
        light = status.get(outputs.light_object) if outputs.light_object else None
        if isinstance(light, dict):
            if _number(light.get("value")):
                outputs.light = light["value"] > 0
            elif isinstance(light.get("color_data"), list):
                outputs.light = any(
                    channel > 0 for pixel in light["color_data"] if isinstance(pixel, list)
                    for channel in pixel if _number(channel)
                )

        webhooks = status.get("webhooks")
        if isinstance(webhooks, dict):
            self.link.klippy = _string(webhooks, "state", self.link.klippy)
            self.link.klippy_message = _string(webhooks, "state_message", self.link.klippy_message)

    def event_key(self):
        """Everything whose change must reach the panel at once rather than on the next tick."""
        link = self.link
        job = self.job
        targets = tuple(int(round(heater.target)) for heater in self.thermals.heaters.values())
        last = self.history.last()
        return (
            link.connected,
            link.klippy,
            job.state,
            job.filename,
            job.metadata_filename,
            job.message,
            targets,
            self.outputs.light,
            (self.outputs.fan_speed or 0) > 0,
            len(self.queue.files),
            self.material.spool_id,
            last["end_time"] if last else None,
        )


def _number_or_none(value):
    return value if _number(value) else None


def _positive(value):
    return value if _number(value) and value > 0 else None
