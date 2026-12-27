#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace alabaster_screen {

struct PrinterEntry {
    std::string name;
    std::string moonraker_host = "127.0.0.1";
    int moonraker_port = 7125;
    std::string moonraker_api_key;
};

/** A material preset. A missing temperature leaves that heater alone. */
struct Preset {
    std::string name;
    std::optional<int> extruder;
    std::optional<int> bed;
};

struct Config {
    /** Empty means: follow the system, then English. */
    std::string language;
    /** A profile id, or "auto" to pick one from the display. */
    std::string screen = "auto";
    int rotation = 0;
    std::vector<PrinterEntry> printers;
    std::vector<Preset> presets;

    /** Messages for lines that were ignored, in file order. */
    std::vector<std::string> warnings;
};

/** Alabaster's own starting presets, used when the file defines none. */
std::vector<Preset> default_presets();

/**
 * Parses AlabasterScreen.conf. Same shape as KlipperScreen.conf: `[main]`,
 * named `[printer <name>]` sections, `key: value` or `key = value`, and `#` or
 * `;` comments. Never throws; anything it cannot use becomes a warning.
 */
Config parse_config(std::string_view text);

} // namespace alabaster_screen
