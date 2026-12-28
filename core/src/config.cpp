#include "alabaster_screen/config.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <utility>

namespace alabaster_screen {

namespace {

std::string_view trim(std::string_view text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) text.remove_prefix(1);
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) text.remove_suffix(1);
    return text;
}

std::string lower(std::string_view text) {
    std::string result(text);
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

std::optional<int> parse_int(std::string_view text) {
    int value = 0;
    const auto* end = text.data() + text.size();
    const auto [ptr, ec] = std::from_chars(text.data(), end, value);
    if (ec != std::errc() || ptr != end) return std::nullopt;
    return value;
}

std::optional<bool> parse_bool(std::string_view text) {
    const std::string choice = lower(text);
    if (choice == "true" || choice == "yes" || choice == "on" || choice == "1") return true;
    if (choice == "false" || choice == "no" || choice == "off" || choice == "0") return false;
    return std::nullopt;
}

std::vector<std::string> split_names(std::string_view text) {
    std::vector<std::string> names;
    while (!text.empty()) {
        const auto comma = text.find(',');
        const std::string_view name = trim(text.substr(0, comma));
        if (!name.empty() && lower(name) != "none") names.emplace_back(name);
        text = comma == std::string_view::npos ? std::string_view() : text.substr(comma + 1);
    }
    return names;
}

enum class Section { None, Main, Graph, Printer, Preset, Unknown };

} // namespace

std::vector<Preset> default_presets() {
    return {{"PLA", 210, 60}, {"PETG", 240, 80}, {"ABS", 250, 100}};
}

const char* home_view_name(HomeView view) {
    switch (view) {
    case HomeView::QuickControls: return "quick_controls";
    case HomeView::RecentFiles: return "recent_files";
    default: return "ready_check";
    }
}

Config parse_config(std::string_view text) {
    Config config;
    Section section = Section::None;
    std::size_t line_number = 0;
    bool presets_seen = false;

    auto warn = [&](const std::string& message) {
        config.warnings.push_back("line " + std::to_string(line_number) + ": " + message);
    };

    while (!text.empty()) {
        const auto newline = text.find('\n');
        std::string_view line = text.substr(0, newline);
        text = newline == std::string_view::npos ? std::string_view() : text.substr(newline + 1);
        ++line_number;

        line = trim(line);
        if (line.empty() || line.front() == '#' || line.front() == ';') continue;

        if (line.front() == '[') {
            if (line.back() != ']') {
                warn("unterminated section header");
                section = Section::Unknown;
                continue;
            }
            const std::string_view header = trim(line.substr(1, line.size() - 2));
            const auto space = header.find(' ');
            const std::string kind = lower(header.substr(0, space));
            const std::string_view name =
                space == std::string_view::npos ? std::string_view() : trim(header.substr(space + 1));
            if (kind == "main" && name.empty()) {
                section = Section::Main;
            } else if (kind == "graph" && name.empty()) {
                section = Section::Graph;
            } else if (kind == "printer" && !name.empty()) {
                section = Section::Printer;
                PrinterEntry printer;
                printer.name = std::string(name);
                config.printers.push_back(std::move(printer));
            } else if (kind == "preset" && !name.empty()) {
                section = Section::Preset;
                presets_seen = true;
                config.presets.push_back(Preset{std::string(name), std::nullopt, std::nullopt});
            } else {
                warn("unknown section [" + std::string(header) + "]");
                section = Section::Unknown;
            }
            continue;
        }

        const auto separator = line.find_first_of(":=");
        if (separator == std::string_view::npos) {
            warn("expected key: value");
            continue;
        }
        const std::string key = lower(trim(line.substr(0, separator)));
        const std::string_view value = trim(line.substr(separator + 1));

        auto integer = [&](auto assign) {
            if (auto parsed = parse_int(value)) {
                assign(*parsed);
            } else {
                warn(key + " is not a whole number");
            }
        };

        auto boolean = [&](auto assign) {
            if (auto parsed = parse_bool(value)) {
                assign(*parsed);
            } else {
                warn(key + " must be true or false");
            }
        };
        auto between = [&](int lowest, int highest, int& target) {
            integer([&](int v) {
                if (v >= lowest && v <= highest) {
                    target = v;
                } else {
                    warn(key + " must be from " + std::to_string(lowest) + " to " + std::to_string(highest));
                }
            });
        };

        switch (section) {
        case Section::Main:
            if (key == "language") {
                config.language = std::string(value);
            } else if (key == "screen") {
                config.screen = value.empty() ? "auto" : lower(value);
            } else if (key == "startup_animation") {
                boolean([&](bool v) { config.startup_animation = v; });
            } else if (key == "home_view") {
                bool known = false;
                for (HomeView view : {HomeView::ReadyCheck, HomeView::QuickControls, HomeView::RecentFiles}) {
                    if (lower(value) != home_view_name(view)) continue;
                    config.home_view = view;
                    known = true;
                }
                if (!known) warn("home_view must be ready_check, quick_controls or recent_files");
            } else if (key == "quick_controls") {
                config.quick_controls = value.empty() ? std::nullopt : std::optional(split_names(value));
            } else if (key == "confirm_temperature") {
                boolean([&](bool v) { config.confirm_temperature = v; });
            } else if (key == "clock_after") {
                between(0, 1440, config.clock_minutes);
            } else if (key == "update_check_days") {
                between(0, 365, config.update_check_days);
            } else if (key == "update_install_after") {
                between(0, 1440, config.update_install_minutes);
            } else if (key == "invert_z") {
                boolean([&](bool v) { config.invert_z = v; });
            } else if (key == "mesh_view") {
                const std::string view = lower(value);
                if (view == "2d" || view == "3d") {
                    config.mesh_3d = view == "3d";
                } else {
                    warn("mesh_view must be 2d or 3d");
                }
            } else if (key == "rotation") {
                integer([&](int v) {
                    if (v == 0 || v == 90 || v == 180 || v == 270) {
                        config.rotation = v;
                    } else {
                        warn("rotation must be 0, 90, 180 or 270");
                    }
                });
            } else {
                warn("unknown option " + key);
            }
            break;
        case Section::Graph:
            if (key == "minutes") {
                between(1, 20, config.graph.minutes);
            } else if (key == "maximum") {
                if (value.empty() || lower(value) == "auto") {
                    config.graph.maximum = 0;
                } else {
                    between(50, 600, config.graph.maximum);
                }
            } else if (key == "power") {
                boolean([&](bool v) { config.graph.power = v; });
            } else if (key == "show") {
                config.graph.show = value.empty() ? std::nullopt : std::optional(split_names(value));
            } else {
                warn("unknown option " + key);
            }
            break;
        case Section::Printer: {
            PrinterEntry& printer = config.printers.back();
            if (key == "moonraker_host") {
                printer.moonraker_host = std::string(value);
            } else if (key == "moonraker_port") {
                integer([&](int v) { printer.moonraker_port = v; });
            } else if (key == "moonraker_api_key") {
                printer.moonraker_api_key = std::string(value);
            } else {
                warn("unknown option " + key);
            }
            break;
        }
        case Section::Preset: {
            Preset& preset = config.presets.back();
            if (key == "extruder") {
                integer([&](int v) { preset.extruder = v; });
            } else if (key == "heater_bed") {
                integer([&](int v) { preset.bed = v; });
            } else {
                warn("unknown option " + key);
            }
            break;
        }
        case Section::None:
            warn("option outside a section");
            break;
        case Section::Unknown:
            break;
        }
    }

    if (!presets_seen) config.presets = default_presets();
    return config;
}

namespace {

std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> lines;
    for (std::size_t start = 0; start < text.size();) {
        const std::size_t end = std::min(text.find('\n', start), text.size());
        lines.push_back(text.substr(start, end - start));
        start = end + 1;
    }
    return lines;
}

std::string join_lines(const std::vector<std::string>& lines) {
    std::string result;
    for (const std::string& line : lines) result += line + "\n";
    return result;
}

/** Changes, adds or, without a value, removes an option in the `place`th section of a kind, or in the last one. */
std::string with_option(const std::string& text, std::string_view kind, std::optional<std::size_t> place,
                        const std::string& key, const std::optional<std::string>& value) {
    std::vector<std::string> lines = split_lines(text);
    std::optional<std::size_t> header, option;
    std::size_t seen = 0;
    bool inside = false;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const std::string_view line = trim(lines[i]);
        if (line.empty() || line.front() == '#' || line.front() == ';') continue;
        if (line.front() == '[') {
            const std::string_view name = trim(line.substr(1, line.find(']') - 1));
            inside = lower(name.substr(0, name.find(' '))) == kind && (!place || seen++ == *place);
            if (inside) header = i;
        } else if (inside && lower(trim(line.substr(0, line.find_first_of(":=")))) == key) {
            option = i;
        }
    }

    const std::string line = key + ": " + value.value_or("");
    if (option && value) {
        lines[*option] = line;
    } else if (option) {
        lines.erase(lines.begin() + static_cast<std::ptrdiff_t>(*option));
    } else if (header && value) {
        lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(*header) + 1, line);
    } else if (value) {
        lines.insert(lines.end(), {"", "[" + std::string(kind) + "]", line});
    }

    return join_lines(lines);
}

/** The file with the default presets written out, if it relies on them. */
std::string with_own_presets(const std::string& text) {
    if (parse_config(text + "\n[preset x]\n").presets.size() != 1) return text;
    std::string result = text;
    if (!result.empty() && result.back() != '\n') result += '\n';
    for (const Preset& preset : default_presets()) {
        result += "\n[preset " + preset.name + "]\nextruder: " + std::to_string(*preset.extruder) +
                  "\nheater_bed: " + std::to_string(*preset.bed) + "\n";
    }
    return result;
}

bool is_preset_in_place(const std::vector<Preset>& in_file, const std::vector<Preset>& presets, std::size_t place) {
    return place < presets.size() && place < in_file.size() && in_file[place].name == presets[place].name;
}

std::optional<std::string> written(const std::optional<int>& value) {
    return value ? std::optional(std::to_string(*value)) : std::nullopt;
}

} // namespace

std::string with_main_option(const std::string& text, const std::string& key, const std::string& value) {
    return with_option(text, "main", std::nullopt, key, value);
}

std::string with_graph_option(const std::string& text, const std::string& key, const std::string& value) {
    return with_option(text, "graph", std::nullopt, key, value);
}

std::string join_names(const std::vector<std::string>& names) {
    std::string result;
    for (const std::string& name : names) result += (result.empty() ? "" : ", ") + name;
    return result.empty() ? "none" : result;
}

std::optional<std::string> with_preset(const std::string& text, const std::vector<Preset>& presets, std::size_t place) {
    if (!is_preset_in_place(parse_config(text).presets, presets, place)) return std::nullopt;
    const std::string result =
        with_option(with_own_presets(text), "preset", place, "extruder", written(presets[place].extruder));
    return with_option(result, "preset", place, "heater_bed", written(presets[place].bed));
}

bool can_name_preset(const std::vector<Preset>& presets, const std::string& name) {
    const std::string wanted = lower(trim(name));
    return !wanted.empty() && std::none_of(presets.begin(), presets.end(),
                                           [&](const Preset& preset) { return lower(preset.name) == wanted; });
}

std::string with_new_preset(const std::string& text, const std::string& name) {
    std::string result = with_own_presets(text);
    if (!result.empty() && result.back() != '\n') result += '\n';
    return result + "\n[preset " + std::string(trim(name)) + "]\n";
}

bool can_delete_preset(const std::vector<Preset>& presets) { return presets.size() > 1; }

std::optional<std::string> without_preset(const std::string& text, const std::vector<Preset>& presets, std::size_t place) {
    const std::vector<Preset> before = parse_config(text).presets;
    if (!can_delete_preset(before) || !is_preset_in_place(before, presets, place)) return std::nullopt;

    std::vector<std::string> lines = split_lines(with_own_presets(text));
    std::size_t first = 0, last = 0, seen = 0;
    bool inside = false;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const std::string_view line = trim(lines[i]);
        // Comments after its last option may be about the next section, so they stay.
        if (line.empty() || line.front() == '#' || line.front() == ';') continue;
        if (line.front() == '[') {
            inside = parse_config(std::string(line) + "\nextruder: -1\n").presets.front().extruder == -1 && seen++ == place;
            if (inside) first = i;
        }
        if (inside) last = i;
    }
    if (first > 0 && trim(lines[first - 1]).empty()) --first;
    lines.erase(lines.begin() + static_cast<std::ptrdiff_t>(first), lines.begin() + static_cast<std::ptrdiff_t>(last) + 1);
    return join_lines(lines);
}

} // namespace alabaster_screen
