# AlabasterScreen settings for the Pico 2 W.
# Copy this file to device_config.py on the Pico and fill in the first four
# values. Every other line shows its default. Never commit the real file.

# --- Network (required) ---------------------------------------------------

WIFI_SSID = "your-wifi-name"
WIFI_PASSWORD = "your-wifi-password"

# The printer's Moonraker, as reachable from the Pico's Wi-Fi network.
MOONRAKER_HOST = "printer.local"
# MOONRAKER_HOST = "192.168.1.50"  # an IP address avoids relying on mDNS
MOONRAKER_PORT = 7125

# --- Moonraker access -----------------------------------------------------

# Leave empty when Moonraker's trusted_clients allows the Pico's address.
MOONRAKER_API_KEY = ""
# MOONRAKER_API_KEY = "0123456789abcdef0123456789abcdef"  # from Moonraker's API key

# --- Role -----------------------------------------------------------------

# "glance": beside a printer whose main interface is elsewhere. Shows when the
#           print is done and whether anything is wrong; nothing to operate.
# "console": the printer's only interface. Adds pause, cancel, preheat,
#            reprint and machine controls.
ROLE = "glance"
# ROLE = "console"

# --- Display ----------------------------------------------------------------

# Shown in the corner. Empty uses the printer's host name.
PRINTER_NAME = ""
# PRINTER_NAME = "Voron 2.4"

# 0 or 180. Turns the image and touch together when the board is upside down.
ROTATION = 0
# ROTATION = 180

# The picture the third key shows: "space", or one of "bigtreetech",
# "flashforge", "fluidd", "klipper", "ldo", "mainsail", "mellow", "prusa",
# "qidi", "ratrig", "voron", "vzbot".
IDLE_IMAGE = "space"
# IDLE_IMAGE = "voron"

# --- Clock ------------------------------------------------------------------

# A POSIX time-zone rule, including daylight saving. Default: Norway and
# most of Europe (CET/CEST).
TIMEZONE = "CET-1CEST,M3.5.0,M10.5.0/3"
# TIMEZONE = "GMT0BST,M3.5.0/1,M10.5.0"        # United Kingdom, Ireland
# TIMEZONE = "EET-2EEST,M3.5.0/3,M10.5.0/4"    # Finland, Baltics, Greece
# TIMEZONE = "EST5EDT,M3.2.0,M11.1.0"          # US Eastern
# TIMEZONE = "CST6CDT,M3.2.0,M11.1.0"          # US Central
# TIMEZONE = "MST7MDT,M3.2.0,M11.1.0"          # US Mountain
# TIMEZONE = "PST8PDT,M3.2.0,M11.1.0"          # US Pacific
# TIMEZONE = "AEST-10AEDT,M10.1.0,M4.1.0/3"    # Sydney, Melbourne
# TIMEZONE = "NZST-12NZDT,M9.5.0,M4.1.0/3"     # New Zealand
# TIMEZONE = "JST-9"                           # Japan, no daylight saving
# TIMEZONE = "UTC0"

# Where the Pico gets the time. On a network without internet access, use the
# router or the printer's Raspberry Pi.
NTP_HOST = "pool.ntp.org"
# NTP_HOST = "192.168.1.1"

# --- Printer ----------------------------------------------------------------

# The Klipper object the Console's light tile toggles. Empty hides the control.
LIGHT = ""
# LIGHT = "output_pin caselight"
# LIGHT = "led chamber_light"
# LIGHT = "neopixel toolhead"

# Bed temperature in °C below which a finished part is shown as ready to
# remove. Around 35 suits PEI; glass and textured sheets may want lower.
RELEASE_TEMPERATURE = 35
# RELEASE_TEMPERATURE = 30

# Up to three (name, extruder °C, bed °C) presets for the Console's Heat page.
# Preheat on the Now page picks the one named after the loaded spool's material.
PRESETS = (
    ("PLA", 200, 60),
    ("PETG", 240, 80),
    ("ABS", 250, 100),
)
# PRESETS = (("PLA", 210, 60), ("ASA", 260, 105), ("TPU", 230, 50))
