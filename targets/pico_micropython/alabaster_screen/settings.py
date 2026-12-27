"""Validated device settings read from device_config.py."""

from .clock import TimeZone

ROLES = ("glance", "console")
DEFAULT_PRESETS = (("PLA", 200, 60), ("PETG", 240, 80), ("ABS", 250, 100))
LIGHT_KINDS = ("output_pin", "led", "neopixel", "dotstar", "pca9533", "pca9632")
# The images in alabaster_screen/idle, from tools/art/idle by tools/gen_pico_idle.py.
IDLE_IMAGES = (
    "space", "bigtreetech", "flashforge", "fluidd", "klipper", "ldo", "mainsail",
    "mellow", "prusa", "qidi", "ratrig", "voron", "vzbot",
)


class Settings:
    def __init__(self, source):
        missing = [
            name
            for name in ("WIFI_SSID", "WIFI_PASSWORD", "MOONRAKER_HOST", "MOONRAKER_PORT")
            if not hasattr(source, name)
        ]
        if missing:
            raise ValueError("device_config.py is missing: " + ", ".join(missing))

        self.wifi_ssid = source.WIFI_SSID
        self.wifi_password = source.WIFI_PASSWORD
        self.moonraker_host = source.MOONRAKER_HOST
        self.moonraker_port = source.MOONRAKER_PORT
        self.moonraker_api_key = getattr(source, "MOONRAKER_API_KEY", "")
        self.printer_name = getattr(source, "PRINTER_NAME", "")
        self.role = getattr(source, "ROLE", "glance")
        self.rotation = getattr(source, "ROTATION", 0)
        self.timezone = getattr(source, "TIMEZONE", "CET-1CEST,M3.5.0,M10.5.0/3")
        self.ntp_host = getattr(source, "NTP_HOST", "pool.ntp.org")
        self.light = getattr(source, "LIGHT", "")
        self.release_temperature = getattr(source, "RELEASE_TEMPERATURE", 35)
        self.presets = tuple(getattr(source, "PRESETS", DEFAULT_PRESETS))
        self.idle_image = getattr(source, "IDLE_IMAGE", IDLE_IMAGES[0])

        if not self.wifi_ssid or not self.moonraker_host:
            raise ValueError("WIFI_SSID and MOONRAKER_HOST must not be empty")
        if not isinstance(self.moonraker_port, int) or not 1 <= self.moonraker_port <= 65535:
            raise ValueError("MOONRAKER_PORT must be between 1 and 65535")
        if self.role not in ROLES:
            raise ValueError("ROLE must be \"glance\" or \"console\"")
        if self.rotation not in (0, 180):
            raise ValueError("ROTATION must be 0 or 180")
        TimeZone(self.timezone)
        if self.light and self.light.split(" ", 1)[0] not in LIGHT_KINDS:
            raise ValueError("LIGHT must name a Klipper output_pin or LED, such as \"output_pin caselight\"")
        if not isinstance(self.release_temperature, (int, float)):
            raise ValueError("RELEASE_TEMPERATURE must be a number")
        if not 1 <= len(self.presets) <= 3 or not all(
            len(preset) == 3 and isinstance(preset[0], str) for preset in self.presets
        ):
            raise ValueError("PRESETS must hold one to three (name, extruder, bed) entries")
        if self.idle_image not in IDLE_IMAGES:
            raise ValueError("IDLE_IMAGE must be one of: " + ", ".join(IDLE_IMAGES))

    @property
    def moonraker_address(self):
        return "%s:%d" % (self.moonraker_host, self.moonraker_port)
