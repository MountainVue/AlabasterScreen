#pragma once

#include <array>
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

/** What the graph on Heat draws. */
struct GraphOptions {
    int minutes = 10;
    /** Degrees at the top; 0 follows what is drawn. */
    int maximum = 0;
    bool power = false;
    /** Klipper's names of what to draw. None: the heaters and the chamber. */
    std::optional<std::vector<std::string>> show;
};

inline constexpr std::array<int, 4> kGraphMinutes{1, 5, 10, 20};
inline constexpr std::array<int, 5> kGraphMaximums{0, 100, 200, 300, 400};

/** What Home shows when there is no print and no result of one. */
enum class HomeView { ReadyCheck, QuickControls, RecentFiles };

/** How the file spells it. */
const char* home_view_name(HomeView view);

struct Config {
    /** Empty means: follow the system, then English. */
    std::string language;
    /** A profile id, or "auto" to pick one from the display. */
    std::string screen = "auto";
    int rotation = 0;
    /** For a printer whose bed moves: the up arrow on Move raises the bed, which is Z-. */
    bool invert_z = false;
    bool startup_animation = true;
    HomeView home_view = HomeView::ReadyCheck;
    /** The ids of the `QuickControl`s on Home. None: the first ones the printer has. */
    std::optional<std::vector<std::string>> quick_controls;
    /** Ask before a change of temperature that `should_confirm_targets`. */
    bool confirm_temperature = true;
    /** Minutes without a touch before an idle printer's screen turns into a clock. 0: never. */
    int clock_minutes = 10;
    /** Days between looking for a new version of AlabasterScreen. 0: never. */
    int update_check_days = 1;
    /** Minutes without use before a new version is installed. 0: never. Waits for a check to find one. */
    int update_install_minutes = 0;
    /** The bed mesh as a surface instead of a flat map. */
    bool mesh_3d = false;
    GraphOptions graph;
    std::vector<PrinterEntry> printers;
    std::vector<Preset> presets;

    /** Messages for lines that were ignored, in file order. */
    std::vector<std::string> warnings;
};

/** Alabaster's own starting presets, used when the file defines none. */
std::vector<Preset> default_presets();

/**
 * Parses .AlabasterScreen.conf. Same shape as KlipperScreen.conf: `[main]`,
 * named `[printer <name>]` sections, `key: value` or `key = value`, and `#` or
 * `;` comments. Never throws; anything it cannot use becomes a warning.
 */
Config parse_config(std::string_view text);

/** The file with one option of `[main]` changed or added. Everything else, comments too, stays as it was. */
std::string with_main_option(const std::string& text, const std::string& key, const std::string& value);

/** The same for `[graph]`. */
std::string with_graph_option(const std::string& text, const std::string& key, const std::string& value);

/** How a list of names is written in the file. An empty one is "none". */
std::string join_names(const std::vector<std::string>& names);

/**
 * The same for the presets: writes how `presets[place]` differs from the file.
 * A file that defines none gets all of them, because one section would hide the
 * default ones. Nothing when the file no longer has that preset in that place.
 */
std::optional<std::string> with_preset(const std::string& text, const std::vector<Preset>& presets, std::size_t place);

/** Not blank, and not the name of another preset. */
bool can_name_preset(const std::vector<Preset>& presets, const std::string& name);

/** The file with one more preset at the end, which has no temperatures yet. */
std::string with_new_preset(const std::string& text, const std::string& name);

/** The last one stays, because a file without presets gets the default ones. */
bool can_delete_preset(const std::vector<Preset>& presets);

/** The file without `presets[place]`. Nothing when it no longer has that preset in that place, or no other. */
std::optional<std::string> without_preset(const std::string& text, const std::vector<Preset>& presets, std::size_t place);

} // namespace alabaster_screen
